#include <iostream>
#include <memory>
#include <filesystem>
#include <signal.h>

#include "ui/TUIManager.h"
#include "ui/FileExplorer.h"
#include "ui/ProgressBar.h"
#include "ui/ScrollableTextView.h"
#include "core/TranscriptionManager.h"
#include "core/AudioProcessor.h"
#include "core/WhisperWrapper.h"

using namespace rtspeech;

// 전역 TUI 매니저 인스턴스 (시그널 핸들러용)
TUIManager* g_tuiManager = nullptr;

/**
 * @brief 시그널 핸들러
 */
void signalHandler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        if (g_tuiManager) {
            g_tuiManager->shutdown();
        }
    }
}

/**
 * @brief 메인 애플리케이션 클래스
 */
class RTSpeechApp {
private:
    std::unique_ptr<TranscriptionManager> transcriptionManager;
    TranscriptionConfig config;
    std::filesystem::path selectedFile;
    ITranscriptionEngine::Language selectedLanguage;

    // Observer 객체들을 멤버 변수로 저장 (함수가 끝나도 살아있도록)
    std::shared_ptr<IObserver<TranscriptionEvent>> progressObserver;
    std::shared_ptr<IObserver<TranscriptionEvent>> textViewObserver;

public:
    RTSpeechApp() {
        // 기본 설정 초기화
        config.threads = std::thread::hardware_concurrency();
        config.enableTimestamps = true;

        // Whisper 모델 경로 설정 (기본값)
        config.modelPath = "resources/models/ggml-base.bin";
    }

    /**
     * @brief 애플리케이션 실행
     */
    int run() {
        try {
            // TUI 매니저 초기화
            auto& tui = TUIManager::getInstance();
            g_tuiManager = &tui;

            // 시그널 핸들러 설정
            signal(SIGINT, signalHandler);
            signal(SIGTERM, signalHandler);

            tui.initialize();

            // UI 컴포넌트 생성
            setupUIComponents(tui);

            // 상태 핸들러 등록
            registerStateHandlers(tui);

            // 전사 매니저 초기화
            initTranscriptionManager();

            // 메인 루프 실행
            tui.run();

            return 0;

        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return 1;
        }
    }

private:
    /**
     * @brief UI 컴포넌트 설정
     */
    void setupUIComponents(TUIManager& tui) {
        // 화면 레이아웃 (80x24 기준)
        // Row 0-1: 타이틀 + 구분선
        // Row 2-17: 파일 탐색기 (왼쪽) + 정보 (오른쪽)
        // Row 18-20: 진행바
        // Row 21-22: 상태/로그
        // Row 23: 상태바

        // 파일 탐색기 생성 (왼쪽, row 2부터)
        auto* fileExplorer = tui.addWidget<FileExplorer>(
            "file_explorer", 0, 2, 35, 16
        );

        // 오디오 파일 필터 설정
        fileExplorer->addExtensionFilter("audio", {
            ".mp3", ".wav", ".m4a", ".flac", ".ogg", ".aac"
        });
        fileExplorer->setActiveFilter({
            ".mp3", ".wav", ".m4a", ".flac", ".ogg", ".aac"
        });

        // 파일 선택 콜백 설정
        fileExplorer->setFileSelectedCallback([this, &tui](const std::filesystem::path& path) {
            selectedFile = path;
            tui.setState(UIState::LANGUAGE_SELECTION);
        });

        // 전사 결과 뷰 생성 (오른쪽, row 2부터)
        auto* transcriptionView = tui.addWidget<ScrollableTextView>(
            "transcription_view", 36, 2, 44, 16
        );

        // 진행바 생성 (하단)
        auto* progressBar = tui.addWidget<ProgressBar<float>>(
            "progress_bar", 0, 18, 80, 3
        );
        progressBar->setLabel("Ready");

        // 시작 디렉터리 설정
        fileExplorer->navigateToDirectory(std::filesystem::current_path());
    }

    /**
     * @brief 상태 핸들러 등록
     */
    void registerStateHandlers(TUIManager& tui) {
        // 파일 선택 상태 핸들러
        // [문제 1] 람다 함수 기본 문법
        // - this와 tui를 캡처하고, handleFileSelection(tui)를 호출하는 람다를 작성하세요
        // - 매개변수는 없고, 반환값도 없습니다
        tui.registerStateHandler(UIState::FILE_SELECTION, /* 빈칸 (1) */);

        // 언어 선택 상태 핸들러
        tui.registerStateHandler(UIState::LANGUAGE_SELECTION, [this, &tui]() {
            handleLanguageSelection(tui);
        });

        // 처리 중 상태 핸들러
        tui.registerStateHandler(UIState::PROCESSING, [this, &tui]() {
            handleProcessing(tui);
        });

        // 저장 다이얼로그 상태 핸들러
        tui.registerStateHandler(UIState::SAVE_DIALOG, [this, &tui]() {
            handleSaveDialog(tui);
        });

        // 완료 상태 핸들러
        tui.registerStateHandler(UIState::COMPLETED, [this, &tui]() {
            handleCompleted(tui);
        });
    }

    /**
     * @brief 전사 매니저 초기화
     */
    void initTranscriptionManager() {
        // 모델 경로 확인
        if (!std::filesystem::exists(config.modelPath)) {
            // 사용 가능한 모델 찾기
            auto models = TranscriptionManager::getAvailableModels();
            if (!models.empty()) {
                config.modelPath = models[0].string();
            } else {
                throw std::runtime_error(
                    "No Whisper model found. Please download a model to resources/models/"
                );
            }
        }

        // 전사 매니저 생성
        transcriptionManager = std::make_unique<TranscriptionManager>(config);

        // Whisper 엔진 설정
        auto whisperEngine = std::make_unique<WhisperWrapper>(
            config.modelPath, config.threads
        );
        transcriptionManager->setEngine(std::move(whisperEngine));

        // 오디오 프로세서 설정
        auto audioProcessor = std::make_unique<AudioProcessor>();
        transcriptionManager->setAudioProcessor(std::move(audioProcessor));

        // 이벤트 옵저버 등록
        setupTranscriptionObservers();
    }

    /**
     * @brief 전사 이벤트 옵저버 설정
     */
    void setupTranscriptionObservers() {
        auto& tui = TUIManager::getInstance();

        // 진행바 업데이트 옵저버
        class ProgressObserver : public IObserver<TranscriptionEvent> {
            TUIManager& tui;
        public:
            explicit ProgressObserver(TUIManager& t) : tui(t) {}

            void onUpdate(const TranscriptionEvent& event) override {
                if (event.type == TranscriptionEvent::PROGRESS) {
                    auto* progressBar = tui.getWidget<ProgressBar<float>>("progress_bar");
                    if (progressBar) {
                        progressBar->setValue(event.progress);
                        progressBar->setLabel("Processing: " +
                            std::to_string(static_cast<int>(event.progress * 100)) + "%");
                        tui.refresh();
                    }
                }
            }
        };

        // 텍스트 뷰 업데이트 옵저버
        class TextViewObserver : public IObserver<TranscriptionEvent> {
            TUIManager& tui;
        public:
            explicit TextViewObserver(TUIManager& t) : tui(t) {}

            void onUpdate(const TranscriptionEvent& event) override {
                // 디버그 로그
                std::ofstream logfile("/tmp/whisper_debug.log", std::ios::app);
                logfile << "TextViewObserver::onUpdate called, type=" << event.type
                        << ", has_segment=" << (event.segment.has_value() ? "yes" : "no") << std::endl;

                if (event.type == TranscriptionEvent::SEGMENT_COMPLETED && event.segment) {
                    auto* textView = tui.getWidget<ScrollableTextView>("transcription_view");
                    logfile << "  textView=" << (textView ? "valid" : "null") << std::endl;
                    if (textView) {
                        std::stringstream ss;
                        ss << "[" << formatTime(event.segment->startTime) << "] ";
                        ss << event.segment->text;
                        logfile << "  Calling appendText: " << ss.str() << std::endl;
                        textView->appendText(ss.str());
                        tui.refresh();
                        logfile << "  appendText done" << std::endl;
                    }
                }
                logfile.close();
            }

        private:
            std::string formatTime(float seconds) {
                int mins = static_cast<int>(seconds) / 60;
                int secs = static_cast<int>(seconds) % 60;
                char buffer[10];
                snprintf(buffer, sizeof(buffer), "%02d:%02d", mins, secs);
                return buffer;
            }
        };

        // Observer를 멤버 변수에 저장 (함수가 끝나도 살아있도록)
        progressObserver = std::make_shared<ProgressObserver>(tui);
        textViewObserver = std::make_shared<TextViewObserver>(tui);

        transcriptionManager->attach(progressObserver);
        transcriptionManager->attach(textViewObserver);
    }

    /**
     * @brief 파일 선택 처리
     */
    void handleFileSelection(TUIManager& tui) {
        // 파일 선택 상태에서는 대기만 함
        // 실제 파일 선택은 FileExplorer에서 Enter 키를 눌렀을 때 발생
        // (수동으로 상태 전환 필요)
    }

    /**
     * @brief 언어 선택 처리
     */
    void handleLanguageSelection(TUIManager& tui) {
        // 언어 선택 다이얼로그
        auto languages = WhisperWrapper::getSupportedLanguages();

        // 간단한 선택을 위해 메시지 표시
        tui.showMessage("Press [E] for English, [K] for Korean, [A] for Auto-detect");

        // 실제 구현에서는 키 입력을 받아 처리
        selectedLanguage = ITranscriptionEngine::Language::AUTO_DETECT;

        tui.setState(UIState::PROCESSING);
        startTranscription();
    }

    /**
     * @brief 전사 시작
     */
    void startTranscription() {
        if (transcriptionManager && !selectedFile.empty()) {
            config.language = selectedLanguage;
            transcriptionManager->updateConfig(config);
            transcriptionManager->processFile(selectedFile);
        }
    }

    /**
     * @brief 처리 중 상태 처리
     */
    void handleProcessing(TUIManager& tui) {
        // 펜딩 이벤트 처리 (메인 스레드에서)
        if (transcriptionManager) {
            transcriptionManager->processPendingEvents();
        }

        // 처리 완료 대기
        if (!transcriptionManager->isTranscribing()) {
            tui.setState(UIState::SAVE_DIALOG);
        }
    }

    /**
     * @brief 저장 다이얼로그 처리
     */
    void handleSaveDialog(TUIManager& tui) {
        std::string filename = tui.showInputDialog(
            "Enter filename to save transcription:",
            "transcription.txt"
        );

        if (!filename.empty()) {
            transcriptionManager->saveTranscription(filename, "txt");
            tui.showMessage("Transcription saved to " + filename);
            tui.setState(UIState::COMPLETED);
        }
    }

    /**
     * @brief 완료 상태 처리
     */
    void handleCompleted(TUIManager& tui) {
        if (tui.showConfirmDialog("Process another file?")) {
            // 초기화
            auto* textView = tui.getWidget<ScrollableTextView>("transcription_view");
            if (textView) {
                textView->clear();
            }

            auto* progressBar = tui.getWidget<ProgressBar<float>>("progress_bar");
            if (progressBar) {
                progressBar->setValue(0.0f);
                progressBar->setLabel("Ready");
            }

            tui.setState(UIState::FILE_SELECTION);
        } else {
            tui.shutdown();
        }
    }
};

/**
 * @brief 메인 함수
 */
int main(int argc, char* argv[]) {
    std::cout << "RTSpeech - Real-Time Speech to Text Converter" << std::endl;
    std::cout << "Starting TUI interface..." << std::endl;

    RTSpeechApp app;
    return app.run();
}