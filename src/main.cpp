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
        // 파일 탐색기 생성
        auto* fileExplorer = tui.addWidget<FileExplorer>(
            "file_explorer", 1, 3, 30, 15
        );

        // 오디오 파일 필터 설정
        fileExplorer->addExtensionFilter("audio", {
            ".mp3", ".wav", ".m4a", ".flac", ".ogg", ".aac"
        });
        fileExplorer->setActiveFilter({
            ".mp3", ".wav", ".m4a", ".flac", ".ogg", ".aac"
        });

        // 진행바 생성
        auto* progressBar = tui.addWidget<ProgressBar<float>>(
            "progress_bar", 1, 20, 68, 3
        );
        progressBar->setLabel("Ready");

        // 전사 결과 뷰 생성
        auto* transcriptionView = tui.addWidget<ScrollableTextView>(
            "transcription_view", 1, 8, 68, 10
        );

        // 시작 디렉터리 설정
        fileExplorer->navigateToDirectory(std::filesystem::current_path());
    }

    /**
     * @brief 상태 핸들러 등록
     */
    void registerStateHandlers(TUIManager& tui) {
        // 파일 선택 상태 핸들러
        tui.registerStateHandler(UIState::FILE_SELECTION, [this, &tui]() {
            handleFileSelection(tui);
        });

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
                if (event.type == TranscriptionEvent::SEGMENT_COMPLETED && event.segment) {
                    auto* textView = tui.getWidget<ScrollableTextView>("transcription_view");
                    if (textView) {
                        std::stringstream ss;
                        ss << "[" << formatTime(event.segment->startTime) << "] ";
                        ss << event.segment->text;
                        textView->appendText(ss.str());
                        tui.refresh();
                    }
                }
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

        auto progressObs = std::make_shared<ProgressObserver>(tui);
        auto textObs = std::make_shared<TextViewObserver>(tui);

        transcriptionManager->attach(progressObs);
        transcriptionManager->attach(textObs);
    }

    /**
     * @brief 파일 선택 처리
     */
    void handleFileSelection(TUIManager& tui) {
        auto* fileExplorer = tui.getWidget<FileExplorer>("file_explorer");
        if (fileExplorer) {
            auto selected = fileExplorer->getSelectedPath();
            if (selected && std::filesystem::is_regular_file(*selected)) {
                selectedFile = *selected;
                tui.setState(UIState::LANGUAGE_SELECTION);
            }
        }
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