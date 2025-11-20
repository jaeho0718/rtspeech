#ifndef WHISPER_WRAPPER_H
#define WHISPER_WRAPPER_H

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <atomic>
#include <filesystem>

namespace rtspeech {

// Forward declaration
struct WhisperContext;

/**
 * @brief 전사 엔진 인터페이스
 */
class ITranscriptionEngine {
public:
    enum class Language {
        ENGLISH,
        KOREAN,
        AUTO_DETECT
    };

    struct TranscriptionSegment {
        float startTime;
        float endTime;
        std::string text;
        float confidence;
    };

    using ProgressCallback = std::function<void(float progress)>;
    using SegmentCallback = std::function<void(const TranscriptionSegment&)>;

    virtual ~ITranscriptionEngine() = default;

    /**
     * @brief 전사 시작
     * @param audio 오디오 데이터 (float 배열, -1.0 ~ 1.0 정규화)
     * @param sampleRate 샘플링 레이트
     * @param language 언어 설정
     */
    virtual void startTranscription(
        const std::vector<float>& audio,
        int sampleRate,
        Language language
    ) = 0;

    /**
     * @brief 전사 중지
     */
    virtual void stopTranscription() = 0;

    /**
     * @brief 전사 진행 중 여부
     * @return true if transcribing, false otherwise
     */
    virtual bool isTranscribing() const = 0;

    /**
     * @brief 진행률 콜백 설정
     */
    virtual void setProgressCallback(ProgressCallback callback) = 0;

    /**
     * @brief 세그먼트 콜백 설정
     */
    virtual void setSegmentCallback(SegmentCallback callback) = 0;
};

/**
 * @brief Whisper.cpp 래퍼 클래스
 */
class WhisperWrapper : public ITranscriptionEngine {
private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;  // PIMPL 패턴

    std::atomic<bool> isProcessing{false};
    ProgressCallback progressCallback;
    SegmentCallback segmentCallback;

public:
    /**
     * @brief 생성자
     * @param modelPath Whisper 모델 파일 경로
     * @param threads 사용할 스레드 수
     */
    explicit WhisperWrapper(
        const std::filesystem::path& modelPath,
        int threads = 4
    );

    ~WhisperWrapper() override;

    // 이동 생성자/대입 연산자
    WhisperWrapper(WhisperWrapper&& other) noexcept;
    WhisperWrapper& operator=(WhisperWrapper&& other) noexcept;

    // 복사 금지
    WhisperWrapper(const WhisperWrapper&) = delete;
    WhisperWrapper& operator=(const WhisperWrapper&) = delete;

    /**
     * @brief 전사 시작
     */
    void startTranscription(
        const std::vector<float>& audio,
        int sampleRate,
        Language language
    ) override;

    /**
     * @brief 전사 중지
     */
    void stopTranscription() override;

    /**
     * @brief 전사 진행 중 여부
     */
    bool isTranscribing() const override {
        return isProcessing.load();
    }

    /**
     * @brief 진행률 콜백 설정
     */
    void setProgressCallback(ProgressCallback callback) override {
        progressCallback = callback;
    }

    /**
     * @brief 세그먼트 콜백 설정
     */
    void setSegmentCallback(SegmentCallback callback) override {
        segmentCallback = callback;
    }

    /**
     * @brief 모델 로드 여부 확인
     * @return true if model is loaded
     */
    bool isModelLoaded() const;

    /**
     * @brief 지원 언어 목록 가져오기
     * @return 지원 언어 벡터
     */
    static std::vector<std::pair<Language, std::string>> getSupportedLanguages();

private:
    /**
     * @brief 언어 코드 변환
     */
    static std::string languageToCode(Language lang);
};

} // namespace rtspeech

#endif // WHISPER_WRAPPER_H