#include "AudioProcessor.h"
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <cstdlib>

namespace rtspeech {

// PIMPL 구조체
struct AudioProcessor::Impl {
    // 내부 데이터 (향후 확장 가능)
    std::vector<int16_t> rawSamples;
};

AudioProcessor::AudioProcessor()
    : pImpl(std::make_unique<Impl>()),
      isLoaded(false) {
    audioInfo = {};
}

AudioProcessor::~AudioProcessor() = default;

AudioProcessor::AudioProcessor(AudioProcessor&& other) noexcept = default;
AudioProcessor& AudioProcessor::operator=(AudioProcessor&& other) noexcept = default;

bool AudioProcessor::loadAudio(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == ".wav") {
        return loadWAV(path);
    } else if (ext == ".mp3") {
        return loadMP3(path);
    } else {
        return loadWithFFmpeg(path);
    }
}

bool AudioProcessor::loadWAV(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }

    // WAV 헤더 읽기
    struct WAVHeader {
        char riff[4];          // "RIFF"
        uint32_t fileSize;
        char wave[4];          // "WAVE"
        char fmt[4];           // "fmt "
        uint32_t fmtSize;
        uint16_t audioFormat;
        uint16_t numChannels;
        uint32_t sampleRate;
        uint32_t byteRate;
        uint16_t blockAlign;
        uint16_t bitsPerSample;
    } header;

    file.read(reinterpret_cast<char*>(&header), sizeof(WAVHeader));

    if (std::strncmp(header.riff, "RIFF", 4) != 0 ||
        std::strncmp(header.wave, "WAVE", 4) != 0) {
        return false;
    }

    // data 청크 찾기
    char chunkId[4];
    uint32_t chunkSize;

    while (file.read(chunkId, 4)) {
        file.read(reinterpret_cast<char*>(&chunkSize), sizeof(uint32_t));

        if (std::strncmp(chunkId, "data", 4) == 0) {
            break;
        }

        file.seekg(chunkSize, std::ios::cur);
    }

    // 오디오 정보 설정
    audioInfo.sampleRate = header.sampleRate;
    audioInfo.channels = header.numChannels;
    audioInfo.bitsPerSample = header.bitsPerSample;
    audioInfo.totalSamples = chunkSize / (header.bitsPerSample / 8);
    audioInfo.duration = static_cast<double>(audioInfo.totalSamples) /
                        (audioInfo.sampleRate * audioInfo.channels);
    audioInfo.format = "WAV";

    // 샘플 데이터 읽기
    pImpl->rawSamples.resize(audioInfo.totalSamples);
    file.read(reinterpret_cast<char*>(pImpl->rawSamples.data()),
              chunkSize);

    // float 배열로 변환 (정규화)
    audioData.resize(audioInfo.totalSamples);
    float maxValue = static_cast<float>(1 << (audioInfo.bitsPerSample - 1));

    for (size_t i = 0; i < audioInfo.totalSamples; ++i) {
        audioData[i] = static_cast<float>(pImpl->rawSamples[i]) / maxValue;
    }

    // 스테레오면 모노로 변환
    if (audioInfo.channels == 2) {
        convertToMono();
    }

    isLoaded = true;
    return true;
}

bool AudioProcessor::loadMP3(const std::filesystem::path& path) {
    // MP3 디코딩은 외부 라이브러리 필요 (minimp3 등)
    // 현재는 스텁 구현
    (void)path;
    return false;
}

bool AudioProcessor::loadWithFFmpeg(const std::filesystem::path& path) {
    // FFmpeg를 사용해서 임시 WAV 파일로 변환
    std::filesystem::path tempWav = std::filesystem::temp_directory_path() / "rtspeech_temp.wav";

    // FFmpeg 명령어 구성: 16kHz, 모노, WAV 형식으로 변환
    std::string cmd = "ffmpeg -i \"" + path.string() +
                      "\" -ar 16000 -ac 1 -f wav \"" + tempWav.string() +
                      "\" -y 2>/dev/null";

    int result = std::system(cmd.c_str());

    if (result != 0) {
        return false;
    }

    // 변환된 WAV 파일 로드
    bool success = loadWAV(tempWav);

    // 임시 파일 삭제
    try {
        std::filesystem::remove(tempWav);
    } catch (...) {
        // 삭제 실패는 무시
    }

    return success;
}

void AudioProcessor::resample(int targetSampleRate) {
    if (!isLoaded || audioInfo.sampleRate == targetSampleRate) {
        return;
    }

    float ratio = static_cast<float>(targetSampleRate) / audioInfo.sampleRate;
    size_t newSize = static_cast<size_t>(audioData.size() * ratio);

    std::vector<float> resampled(newSize);

    // 선형 보간 리샘플링
    for (size_t i = 0; i < newSize; ++i) {
        float srcIndex = i / ratio;
        size_t index0 = static_cast<size_t>(srcIndex);
        size_t index1 = std::min(index0 + 1, audioData.size() - 1);
        float frac = srcIndex - index0;

        resampled[i] = audioData[index0] * (1.0f - frac) +
                      audioData[index1] * frac;
    }

    audioData = std::move(resampled);
    audioInfo.sampleRate = targetSampleRate;
    audioInfo.totalSamples = newSize;
}

bool AudioProcessor::isSupported(const std::filesystem::path& path) const {
    auto supportedFormats = getSupportedFormats();
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    return std::find(supportedFormats.begin(), supportedFormats.end(), ext)
           != supportedFormats.end();
}

void AudioProcessor::normalize(float peakValue) {
    if (audioData.empty()) return;

    float currentPeak = AudioUtils::findPeak(audioData);
    if (currentPeak < 0.0001f) return;

    float scale = peakValue / currentPeak;
    for (auto& sample : audioData) {
        sample *= scale;
    }
}

void AudioProcessor::convertToMono() {
    if (audioInfo.channels <= 1) return;

    size_t monoSamples = audioData.size() / audioInfo.channels;
    std::vector<float> mono(monoSamples);

    for (size_t i = 0; i < monoSamples; ++i) {
        float sum = 0.0f;
        for (int ch = 0; ch < audioInfo.channels; ++ch) {
            sum += audioData[i * audioInfo.channels + ch];
        }
        mono[i] = sum / audioInfo.channels;
    }

    audioData = std::move(mono);
    audioInfo.channels = 1;
    audioInfo.totalSamples = monoSamples;
}

void AudioProcessor::removeNoise(float threshold) {
    for (auto& sample : audioData) {
        if (std::abs(sample) < threshold) {
            sample = 0.0f;
        }
    }
}

std::vector<std::pair<float, float>> AudioProcessor::detectVoiceActivity() {
    std::vector<std::pair<float, float>> segments;

    // 간단한 VAD: RMS 기반
    const size_t windowSize = audioInfo.sampleRate / 10; // 100ms
    const float threshold = 0.02f;

    bool inVoice = false;
    float startTime = 0.0f;

    for (size_t i = 0; i < audioData.size(); i += windowSize) {
        size_t end = std::min(i + windowSize, audioData.size());
        std::vector<float> window(audioData.begin() + i,
                                 audioData.begin() + end);

        float rms = AudioUtils::calculateRMS(window);
        float time = static_cast<float>(i) / audioInfo.sampleRate;

        if (rms > threshold && !inVoice) {
            inVoice = true;
            startTime = time;
        } else if (rms <= threshold && inVoice) {
            inVoice = false;
            segments.push_back({startTime, time});
        }
    }

    if (inVoice) {
        float endTime = static_cast<float>(audioData.size()) / audioInfo.sampleRate;
        segments.push_back({startTime, endTime});
    }

    return segments;
}

std::vector<std::string> AudioProcessor::getSupportedFormats() {
    return {".wav", ".mp3", ".m4a", ".flac", ".ogg", ".aac"};
}

// AudioUtils 구현
namespace AudioUtils {

float calculateResampleRatio(int fromRate, int toRate) {
    return static_cast<float>(toRate) / static_cast<float>(fromRate);
}

float dbToLinear(float db) {
    return std::pow(10.0f, db / 20.0f);
}

float linearToDb(float linear) {
    return 20.0f * std::log10(linear);
}

float calculateRMS(const std::vector<float>& samples) {
    if (samples.empty()) return 0.0f;

    float sum = 0.0f;
    for (float sample : samples) {
        sum += sample * sample;
    }

    return std::sqrt(sum / samples.size());
}

float findPeak(const std::vector<float>& samples) {
    if (samples.empty()) return 0.0f;

    float peak = 0.0f;
    for (float sample : samples) {
        peak = std::max(peak, std::abs(sample));
    }

    return peak;
}

} // namespace AudioUtils

} // namespace rtspeech