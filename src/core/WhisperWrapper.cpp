#include "WhisperWrapper.h"
#include <thread>
#include <iostream>
#include <fstream>
#include <unistd.h>
#include <fcntl.h>
#include "whisper.h"

namespace rtspeech {

// PIMPL 구조체
struct WhisperWrapper::Impl {
    whisper_context* ctx = nullptr;
    bool modelLoaded = false;
    int numThreads = 4;
};

WhisperWrapper::WhisperWrapper(
    const std::filesystem::path& modelPath,
    int threads
) : pImpl(std::make_unique<Impl>()) {
    pImpl->numThreads = threads;

    // Whisper 컨텍스트 파라미터 설정
    whisper_context_params cparams = whisper_context_default_params();
    cparams.use_gpu = false;  // CPU 사용 (GPU 사용시 true)

    // 모델 로딩
    pImpl->ctx = whisper_init_from_file_with_params(modelPath.string().c_str(), cparams);

    if (pImpl->ctx) {
        pImpl->modelLoaded = true;
        std::cout << "Whisper model loaded: " << modelPath << std::endl;
        std::cout << "Using " << threads << " threads" << std::endl;
        std::cout << "Model type: " << whisper_model_type_readable(pImpl->ctx) << std::endl;
    } else {
        std::cerr << "Failed to load model: " << modelPath << std::endl;
        pImpl->modelLoaded = false;
    }
}

WhisperWrapper::~WhisperWrapper() {
    if (pImpl->ctx) {
        whisper_free(pImpl->ctx);
        pImpl->ctx = nullptr;
    }
}

// 이동 생성자/대입은 atomic 때문에 삭제됨 (헤더 파일 참조)

void WhisperWrapper::startTranscription(
    const std::vector<float>& audio,
    int sampleRate,
    Language language
) {
    if (!pImpl->modelLoaded) {
        std::cerr << "Model not loaded!" << std::endl;
        return;
    }

    if (!pImpl->ctx) {
        std::cerr << "Whisper context is null!" << std::endl;
        return;
    }

    isProcessing.store(true);

    // 비동기 처리를 위한 스레드 시작
    std::thread([this, audio, sampleRate, language]() {
        // Whisper 파라미터 설정
        whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);

        // 언어 설정
        std::string langCode = languageToCode(language);
        if (langCode != "auto") {
            params.language = langCode.c_str();
        } else {
            params.language = nullptr;  // auto-detect
        }

        params.n_threads = pImpl->numThreads;
        params.print_progress = false;  // 진행률은 콜백으로 처리
        params.print_realtime = false;
        params.print_timestamps = false;

        // 실시간 세그먼트 콜백 설정
        params.new_segment_callback = [](whisper_context* ctx, whisper_state* state, int n_new, void* user_data) {
            auto* wrapper = static_cast<WhisperWrapper*>(user_data);
            if (wrapper->segmentCallback) {
                int n_segments = whisper_full_n_segments(ctx);

                // 디버그: 파일에 로그 기록
                std::ofstream logfile("/tmp/whisper_debug.log", std::ios::app);
                logfile << "Callback called! n_new=" << n_new << ", total_segments=" << n_segments << std::endl;

                for (int i = n_segments - n_new; i < n_segments; ++i) {
                    TranscriptionSegment seg;
                    seg.startTime = whisper_full_get_segment_t0(ctx, i) * 0.01f;
                    seg.endTime = whisper_full_get_segment_t1(ctx, i) * 0.01f;
                    seg.text = whisper_full_get_segment_text(ctx, i);
                    seg.confidence = 0.0f;

                    logfile << "Segment " << i << ": " << seg.text << std::endl;
                    wrapper->segmentCallback(seg);
                }
                logfile.close();
            }
        };
        params.new_segment_callback_user_data = this;

        params.progress_callback = [](whisper_context* ctx, whisper_state* state, int progress, void* user_data) {
            auto* wrapper = static_cast<WhisperWrapper*>(user_data);
            if (wrapper->progressCallback) {
                wrapper->progressCallback(progress / 100.0f);
            }
        };
        params.progress_callback_user_data = this;

        // stderr를 일시적으로 리디렉션 (whisper.cpp의 출력 억제)
        int stderr_backup = dup(STDERR_FILENO);
        int devnull = open("/dev/null", O_WRONLY);
        dup2(devnull, STDERR_FILENO);
        close(devnull);

        // 전사 실행
        int result = whisper_full(pImpl->ctx, params, audio.data(), static_cast<int>(audio.size()));

        // stderr 복원
        dup2(stderr_backup, STDERR_FILENO);
        close(stderr_backup);

        // 전사 완료 (세그먼트는 이미 실시간 콜백으로 전달됨)
        isProcessing.store(false);
    }).detach();
}

void WhisperWrapper::stopTranscription() {
    isProcessing.store(false);
    // Note: whisper.cpp doesn't have a built-in abort mechanism
    // The transcription will complete but the flag will be set to false
}

bool WhisperWrapper::isModelLoaded() const {
    return pImpl->modelLoaded;
}

std::vector<std::pair<ITranscriptionEngine::Language, std::string>>
WhisperWrapper::getSupportedLanguages() {
    return {
        {Language::ENGLISH, "English"},
        {Language::KOREAN, "Korean"},
        {Language::AUTO_DETECT, "Auto Detect"}
    };
}

std::string WhisperWrapper::languageToCode(Language lang) {
    switch (lang) {
        case Language::ENGLISH:
            return "en";
        case Language::KOREAN:
            return "ko";
        case Language::AUTO_DETECT:
        default:
            return "auto";
    }
}

} // namespace rtspeech