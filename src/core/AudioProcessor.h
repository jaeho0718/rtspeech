#ifndef AUDIO_PROCESSOR_H
#define AUDIO_PROCESSOR_H

#include <vector>
#include <filesystem>
#include <memory>
#include <optional>

namespace rtspeech {

/**
 * @brief 오디오 처리 인터페이스
 */
class IAudioProcessor {
public:
    struct AudioInfo {
        int sampleRate;
        int channels;
        int bitsPerSample;
        size_t totalSamples;
        double duration;  // seconds
        std::string format;
    };

    virtual ~IAudioProcessor() = default;

    /**
     * @brief 오디오 파일 로드
     * @param path 파일 경로
     * @return 성공 여부
     */
    virtual bool loadAudio(const std::filesystem::path& path) = 0;

    /**
     * @brief 오디오 데이터 가져오기 (모노, 정규화)
     * @return float 벡터 (-1.0 ~ 1.0)
     */
    virtual std::vector<float> getAudioData() const = 0;

    /**
     * @brief 오디오 정보 가져오기
     * @return 오디오 정보
     */
    virtual AudioInfo getAudioInfo() const = 0;

    /**
     * @brief 리샘플링
     * @param targetSampleRate 목표 샘플레이트
     */
    virtual void resample(int targetSampleRate) = 0;

    /**
     * @brief 지원 형식 확인
     * @param path 파일 경로
     * @return 지원 여부
     */
    virtual bool isSupported(const std::filesystem::path& path) const = 0;
};

/**
 * @brief 오디오 프로세서 구현 클래스
 */
class AudioProcessor : public IAudioProcessor {
private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;  // PIMPL 패턴

    std::vector<float> audioData;
    AudioInfo audioInfo;
    bool isLoaded = false;

public:
    AudioProcessor();
    ~AudioProcessor() override;

    // 이동 생성자/대입
    AudioProcessor(AudioProcessor&& other) noexcept;
    AudioProcessor& operator=(AudioProcessor&& other) noexcept;

    // 복사 금지
    AudioProcessor(const AudioProcessor&) = delete;
    AudioProcessor& operator=(const AudioProcessor&) = delete;

    /**
     * @brief 오디오 파일 로드
     */
    bool loadAudio(const std::filesystem::path& path) override;

    /**
     * @brief 오디오 데이터 가져오기
     */
    std::vector<float> getAudioData() const override {
        return audioData;
    }

    /**
     * @brief 오디오 정보 가져오기
     */
    AudioInfo getAudioInfo() const override {
        return audioInfo;
    }

    /**
     * @brief 리샘플링
     */
    void resample(int targetSampleRate) override;

    /**
     * @brief 지원 형식 확인
     */
    bool isSupported(const std::filesystem::path& path) const override;

    /**
     * @brief 정규화
     * @param peakValue 피크 값 (기본: 0.95)
     */
    void normalize(float peakValue = 0.95f);

    /**
     * @brief 스테레오를 모노로 변환
     */
    void convertToMono();

    /**
     * @brief 노이즈 제거
     * @param threshold 임계값
     */
    void removeNoise(float threshold = 0.01f);

    /**
     * @brief VAD (Voice Activity Detection)
     * @return 음성 구간 (시작, 끝) 쌍
     */
    std::vector<std::pair<float, float>> detectVoiceActivity();

    /**
     * @brief 지원 형식 목록
     * @return 확장자 목록
     */
    static std::vector<std::string> getSupportedFormats();

private:
    /**
     * @brief WAV 파일 로드
     */
    bool loadWAV(const std::filesystem::path& path);

    /**
     * @brief MP3 파일 로드
     */
    bool loadMP3(const std::filesystem::path& path);

    /**
     * @brief 기타 형식 로드 (ffmpeg 사용)
     */
    bool loadWithFFmpeg(const std::filesystem::path& path);
};

/**
 * @brief 오디오 유틸리티 함수들
 */
namespace AudioUtils {
    /**
     * @brief 샘플레이트 변환 비율 계산
     */
    float calculateResampleRatio(int fromRate, int toRate);

    /**
     * @brief dB to Linear
     */
    float dbToLinear(float db);

    /**
     * @brief Linear to dB
     */
    float linearToDb(float linear);

    /**
     * @brief RMS 계산
     */
    float calculateRMS(const std::vector<float>& samples);

    /**
     * @brief 피크 찾기
     */
    float findPeak(const std::vector<float>& samples);
}

} // namespace rtspeech

#endif // AUDIO_PROCESSOR_H