#ifndef TRANSCRIPTION_MANAGER_H
#define TRANSCRIPTION_MANAGER_H

#include "../utils/Observer.h"
#include "WhisperWrapper.h"
#include <memory>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <filesystem>
#include <chrono>

namespace rtspeech {

// Forward declarations
class IAudioProcessor;

/**
 * @brief 전사 설정 구조체
 */
struct TranscriptionConfig {
    ITranscriptionEngine::Language language = ITranscriptionEngine::Language::AUTO_DETECT;
    std::string modelPath;
    int threads = 4;
    bool enableTimestamps = true;
    bool enableTranslation = false;
    int maxSegmentLength = 30;  // seconds
};

/**
 * @brief 전사 결과 클래스 (템플릿)
 * @tparam TextType 텍스트 타입 (기본: std::string)
 */
template<typename TextType = std::string>
class TranscriptionResult {
public:
    struct Segment {
        float startTime;
        float endTime;
        TextType text;
        float confidence;
    };

private:
    std::vector<Segment> segments;
    TextType fullText;
    std::chrono::steady_clock::time_point startTime;
    std::chrono::steady_clock::time_point endTime;
    std::filesystem::path sourceFile;

public:
    /**
     * @brief 세그먼트 추가
     */
    void addSegment(float start, float end, const TextType& text, float confidence = 1.0f) {
        segments.push_back({start, end, text, confidence});
        if (!fullText.empty()) {
            fullText += " ";
        }
        fullText += text;
    }

    /**
     * @brief 전체 텍스트 가져오기
     */
    const TextType& getFullText() const {
        return fullText;
    }

    /**
     * @brief 세그먼트 목록 가져오기
     */
    const std::vector<Segment>& getSegments() const {
        return segments;
    }

    /**
     * @brief 처리 시간 가져오기
     * @return 처리 시간 (밀리초)
     */
    std::chrono::milliseconds getProcessingTime() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    }

    /**
     * @brief 시작 시간 설정
     */
    void setStartTime(std::chrono::steady_clock::time_point time) {
        startTime = time;
    }

    /**
     * @brief 종료 시간 설정
     */
    void setEndTime(std::chrono::steady_clock::time_point time) {
        endTime = time;
    }

    /**
     * @brief 소스 파일 설정
     */
    void setSourceFile(const std::filesystem::path& path) {
        sourceFile = path;
    }

    /**
     * @brief SRT 형식으로 내보내기
     * @return SRT 형식 문자열
     */
    std::string toSRT() const {
        std::stringstream ss;
        int index = 1;

        for (const auto& seg : segments) {
            ss << index++ << "\n";
            ss << formatTime(seg.startTime) << " --> " << formatTime(seg.endTime) << "\n";
            ss << seg.text << "\n\n";
        }

        return ss.str();
    }

    /**
     * @brief JSON 형식으로 내보내기
     * @return JSON 형식 문자열
     */
    std::string toJSON() const {
        std::stringstream ss;
        ss << "{\n";
        ss << "  \"source\": \"" << sourceFile.string() << "\",\n";
        ss << "  \"processing_time_ms\": " << getProcessingTime().count() << ",\n";
        ss << "  \"full_text\": \"" << escapeJSON(fullText) << "\",\n";
        ss << "  \"segments\": [\n";

        for (size_t i = 0; i < segments.size(); ++i) {
            const auto& seg = segments[i];
            ss << "    {\n";
            ss << "      \"start\": " << seg.startTime << ",\n";
            ss << "      \"end\": " << seg.endTime << ",\n";
            ss << "      \"text\": \"" << escapeJSON(seg.text) << "\",\n";
            ss << "      \"confidence\": " << seg.confidence << "\n";
            ss << "    }";
            if (i < segments.size() - 1) ss << ",";
            ss << "\n";
        }

        ss << "  ]\n";
        ss << "}";
        return ss.str();
    }

private:
    /**
     * @brief 시간을 SRT 형식으로 변환
     */
    static std::string formatTime(float seconds) {
        int hours = static_cast<int>(seconds / 3600);
        int minutes = static_cast<int>((seconds - hours * 3600) / 60);
        int secs = static_cast<int>(seconds - hours * 3600 - minutes * 60);
        int millis = static_cast<int>((seconds - static_cast<int>(seconds)) * 1000);

        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d,%03d",
                hours, minutes, secs, millis);
        return buffer;
    }

    /**
     * @brief JSON 문자열 이스케이프
     */
    static std::string escapeJSON(const std::string& str) {
        std::string result;
        for (char c : str) {
            switch (c) {
                case '"': result += "\\\""; break;
                case '\\': result += "\\\\"; break;
                case '\n': result += "\\n"; break;
                case '\r': result += "\\r"; break;
                case '\t': result += "\\t"; break;
                default: result += c; break;
            }
        }
        return result;
    }
};

/**
 * @brief 전사 이벤트
 */
struct TranscriptionEvent {
    enum Type {
        STARTED,
        PROGRESS,
        SEGMENT_COMPLETED,
        COMPLETED,
        ERROR
    };

    Type type;
    float progress;  // 0.0 ~ 1.0
    std::string message;
    std::optional<ITranscriptionEngine::TranscriptionSegment> segment;
};

/**
 * @brief 전사 매니저 클래스 (Strategy 패턴)
 */
class TranscriptionManager : public Observable<TranscriptionEvent> {
private:
    std::unique_ptr<ITranscriptionEngine> engine;
    std::unique_ptr<IAudioProcessor> audioProcessor;
    TranscriptionConfig config;

    std::thread workerThread;
    std::atomic<bool> isProcessing{false};
    std::atomic<bool> shouldStop{false};

    mutable std::mutex resultMutex;
    TranscriptionResult<> currentResult;

    // 작업 큐 (Producer-Consumer 패턴)
    std::queue<std::filesystem::path> taskQueue;
    std::mutex queueMutex;
    std::condition_variable queueCV;

    // 펜딩 이벤트 큐 (스레드 안전한 UI 업데이트용)
    std::queue<TranscriptionEvent> pendingEvents;
    mutable std::mutex eventsMutex;

public:
    /**
     * @brief 생성자
     */
    explicit TranscriptionManager(const TranscriptionConfig& config);

    /**
     * @brief 소멸자
     */
    ~TranscriptionManager();

    /**
     * @brief 엔진 설정 (Strategy 패턴)
     * @param engine 전사 엔진
     */
    void setEngine(std::unique_ptr<ITranscriptionEngine> engine);

    /**
     * @brief 오디오 프로세서 설정
     * @param processor 오디오 프로세서
     */
    void setAudioProcessor(std::unique_ptr<IAudioProcessor> processor);

    /**
     * @brief 파일 처리 (비동기)
     * @param audioFile 처리할 오디오 파일
     */
    void processFile(const std::filesystem::path& audioFile);

    /**
     * @brief 파일 큐에 추가
     * @param audioFile 추가할 파일
     */
    void queueFile(const std::filesystem::path& audioFile);

    /**
     * @brief 처리 중지
     */
    void stop();

    /**
     * @brief 처리 중 여부
     * @return true if processing
     */
    bool isTranscribing() const {
        return isProcessing.load();
    }

    /**
     * @brief 현재 결과 가져오기
     * @return 전사 결과
     */
    TranscriptionResult<> getCurrentResult() const;

    /**
     * @brief 결과를 파일로 저장
     * @param filename 저장할 파일명
     * @param format 저장 형식 (txt, srt, json)
     */
    void saveTranscription(
        const std::string& filename,
        const std::string& format = "txt"
    );

    /**
     * @brief 설정 변경
     * @param newConfig 새 설정
     */
    void updateConfig(const TranscriptionConfig& newConfig);

    /**
     * @brief 지원 모델 목록 가져오기
     * @return 모델 경로 목록
     */
    static std::vector<std::filesystem::path> getAvailableModels();

    /**
     * @brief 펜딩 이벤트 처리 (메인 스레드에서 호출)
     * @brief 워커 스레드에서 생성된 이벤트를 메인 스레드에서 처리
     */
    void processPendingEvents();

private:
    /**
     * @brief 워커 스레드 함수
     */
    void workerLoop();

    /**
     * @brief 단일 파일 처리
     * @param file 처리할 파일
     */
    void processFileInternal(const std::filesystem::path& file);

    /**
     * @brief 진행률 콜백
     */
    void onProgress(float progress);

    /**
     * @brief 세그먼트 완료 콜백
     */
    void onSegmentCompleted(const ITranscriptionEngine::TranscriptionSegment& segment);
};

} // namespace rtspeech

#endif // TRANSCRIPTION_MANAGER_H