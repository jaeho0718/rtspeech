#include "TranscriptionManager.h"
#include "AudioProcessor.h"
#include <fstream>
#include <iostream>
#include <sstream>

namespace rtspeech {

TranscriptionManager::TranscriptionManager(const TranscriptionConfig& config)
    : config(config) {
}

TranscriptionManager::~TranscriptionManager() {
    stop();
    if (workerThread.joinable()) {
        workerThread.join();
    }
}

void TranscriptionManager::setEngine(std::unique_ptr<ITranscriptionEngine> newEngine) {
    engine = std::move(newEngine);

    // 콜백 설정
    if (engine) {
        engine->setProgressCallback([this](float progress) {
            onProgress(progress);
        });

        engine->setSegmentCallback([this](const ITranscriptionEngine::TranscriptionSegment& seg) {
            onSegmentCompleted(seg);
        });
    }
}

void TranscriptionManager::setAudioProcessor(std::unique_ptr<IAudioProcessor> processor) {
    audioProcessor = std::move(processor);
}

void TranscriptionManager::processFile(const std::filesystem::path& audioFile) {
    if (isProcessing.load()) {
        std::cerr << "Already processing a file!" << std::endl;
        return;
    }

    // 워커 스레드 시작
    if (workerThread.joinable()) {
        workerThread.join();
    }

    workerThread = std::thread([this, audioFile]() {
        processFileInternal(audioFile);
    });
}

void TranscriptionManager::queueFile(const std::filesystem::path& audioFile) {
    std::lock_guard<std::mutex> lock(queueMutex);
    taskQueue.push(audioFile);
    queueCV.notify_one();
}

void TranscriptionManager::stop() {
    shouldStop.store(true);
    isProcessing.store(false);
    queueCV.notify_all();

    if (engine) {
        engine->stopTranscription();
    }
}

TranscriptionResult<> TranscriptionManager::getCurrentResult() const {
    std::lock_guard<std::mutex> lock(resultMutex);
    return currentResult;
}

void TranscriptionManager::saveTranscription(
    const std::string& filename,
    const std::string& format
) {
    std::lock_guard<std::mutex> lock(resultMutex);

    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return;
    }

    if (format == "txt") {
        // 각 세그먼트를 새 줄로 저장
        const auto& segments = currentResult.getSegments();
        for (const auto& seg : segments) {
            file << seg.text << "\n";
        }
    } else if (format == "srt") {
        file << currentResult.toSRT();
    } else if (format == "json") {
        file << currentResult.toJSON();
    } else {
        std::cerr << "Unknown format: " << format << std::endl;
        return;
    }

    file.close();
    std::cout << "Transcription saved to: " << filename << std::endl;
}

void TranscriptionManager::updateConfig(const TranscriptionConfig& newConfig) {
    config = newConfig;
}

std::vector<std::filesystem::path> TranscriptionManager::getAvailableModels() {
    std::vector<std::filesystem::path> models;

    std::filesystem::path modelsDir = "resources/models";
    if (!std::filesystem::exists(modelsDir)) {
        return models;
    }

    for (const auto& entry : std::filesystem::directory_iterator(modelsDir)) {
        if (entry.path().extension() == ".bin") {
            models.push_back(entry.path());
        }
    }

    return models;
}

void TranscriptionManager::workerLoop() {
    while (!shouldStop.load()) {
        std::unique_lock<std::mutex> lock(queueMutex);
        queueCV.wait(lock, [this]() {
            return !taskQueue.empty() || shouldStop.load();
        });

        if (shouldStop.load()) {
            break;
        }

        // [문제 2] STL queue를 활용한 작업 처리 로직
        // - 큐가 비어있지 않은지 확인
        // - 큐의 맨 앞 요소를 가져와 file 변수에 저장
        // - 큐에서 해당 요소를 제거
        // - lock을 해제한 후 processFileInternal(file) 호출
        /* 빈칸 (2) - 시작 */

        /* 빈칸 (2) - 끝 */
    }
}

void TranscriptionManager::processFileInternal(const std::filesystem::path& file) {
    if (!engine || !audioProcessor) {
        std::cerr << "Engine or AudioProcessor not set!" << std::endl;
        return;
    }

    isProcessing.store(true);

    // 시작 이벤트 알림
    TranscriptionEvent startEvent;
    startEvent.type = TranscriptionEvent::STARTED;
    startEvent.progress = 0.0f;
    startEvent.message = "Starting transcription: " + file.filename().string();
    notify(startEvent);

    // 결과 초기화
    {
        std::lock_guard<std::mutex> lock(resultMutex);
        currentResult = TranscriptionResult<>();
        currentResult.setStartTime(std::chrono::steady_clock::now());
        currentResult.setSourceFile(file);
    }

    try {
        // 오디오 파일 로드
        if (!audioProcessor->loadAudio(file)) {
            throw std::runtime_error("Failed to load audio file");
        }

        // 오디오 데이터 가져오기
        auto audioData = audioProcessor->getAudioData();
        auto audioInfo = audioProcessor->getAudioInfo();

        // Whisper는 16kHz를 선호함
        if (audioInfo.sampleRate != 16000) {
            audioProcessor->resample(16000);
            audioData = audioProcessor->getAudioData();
            audioInfo = audioProcessor->getAudioInfo();
        }

        // 전사 시작
        engine->startTranscription(audioData, audioInfo.sampleRate, config.language);

        // 전사 완료 대기
        while (engine->isTranscribing()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // 종료 시간 설정
        {
            std::lock_guard<std::mutex> lock(resultMutex);
            currentResult.setEndTime(std::chrono::steady_clock::now());
        }

        // 완료 이벤트
        TranscriptionEvent completeEvent;
        completeEvent.type = TranscriptionEvent::COMPLETED;
        completeEvent.progress = 1.0f;
        completeEvent.message = "Transcription completed";
        notify(completeEvent);

    } catch (const std::exception& e) {
        std::cerr << "Error during transcription: " << e.what() << std::endl;

        TranscriptionEvent errorEvent;
        errorEvent.type = TranscriptionEvent::ERROR;
        errorEvent.progress = 0.0f;
        errorEvent.message = std::string("Error: ") + e.what();
        notify(errorEvent);
    }

    isProcessing.store(false);
}

void TranscriptionManager::onProgress(float progress) {
    TranscriptionEvent event;
    event.type = TranscriptionEvent::PROGRESS;
    event.progress = progress;
    event.message = "Processing...";
    notify(event);
}

void TranscriptionManager::onSegmentCompleted(
    const ITranscriptionEngine::TranscriptionSegment& segment
) {
    // 디버그 로그
    std::ofstream logfile("/tmp/whisper_debug.log", std::ios::app);
    logfile << "TranscriptionManager::onSegmentCompleted called: " << segment.text << std::endl;
    logfile.close();

    // 결과에 세그먼트 추가
    {
        std::lock_guard<std::mutex> lock(resultMutex);
        currentResult.addSegment(
            segment.startTime,
            segment.endTime,
            segment.text,
            segment.confidence
        );
    }

    // 이벤트를 큐에 추가 (워커 스레드에서 직접 notify하지 않음)
    TranscriptionEvent event;
    event.type = TranscriptionEvent::SEGMENT_COMPLETED;
    event.progress = 0.0f;
    event.message = segment.text;
    event.segment = segment;

    {
        std::lock_guard<std::mutex> lock(eventsMutex);
        pendingEvents.push(event);
    }
}

void TranscriptionManager::processPendingEvents() {
    std::lock_guard<std::mutex> lock(eventsMutex);

    // 디버그 로그
    std::ofstream logfile("/tmp/whisper_debug.log", std::ios::app);
    logfile << "processPendingEvents called, queue size: " << pendingEvents.size() << std::endl;

    int count = 0;
    while (!pendingEvents.empty()) {
        TranscriptionEvent event = pendingEvents.front();
        pendingEvents.pop();
        logfile << "  Processing event " << count++ << ": " << event.message << std::endl;
        notify(event);  // 메인 스레드에서 notify 호출
    }
    logfile.close();
}

} // namespace rtspeech