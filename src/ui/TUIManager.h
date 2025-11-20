#ifndef TUI_MANAGER_H
#define TUI_MANAGER_H

#include <memory>
#include <vector>
#include <map>
#include <functional>
#include <string>
#include <atomic>
#include <ncurses.h>

namespace rtspeech {

// Forward declarations
class Widget;

/**
 * @brief TUI 상태 열거형
 */
enum class UIState {
    FILE_SELECTION,
    LANGUAGE_SELECTION,
    PROCESSING,
    SAVE_DIALOG,
    COMPLETED,
    ERROR
};

/**
 * @brief 기본 위젯 클래스
 */
class Widget {
protected:
    int x, y, width, height;
    bool focused = false;
    bool visible = true;
    WINDOW* window = nullptr;

public:
    Widget(int x, int y, int width, int height)
        : x(x), y(y), width(width), height(height) {}

    virtual ~Widget() {
        if (window) {
            delwin(window);
        }
    }

    /**
     * @brief 위젯 렌더링
     */
    virtual void render() = 0;

    /**
     * @brief 키 입력 처리
     * @param key 입력된 키 코드
     * @return true if handled
     */
    virtual bool handleInput(int key) = 0;

    /**
     * @brief 포커스 설정
     */
    virtual void setFocus(bool focus) {
        this->focused = focus;
        if (focused) {
            render();
        }
    }

    /**
     * @brief 가시성 설정
     */
    void setVisible(bool visible) {
        this->visible = visible;
    }

    /**
     * @brief 위치 이동
     */
    void move(int newX, int newY) {
        x = newX;
        y = newY;
        if (window) {
            mvwin(window, y, x);
        }
    }

    /**
     * @brief 크기 조정
     */
    virtual void resize(int newWidth, int newHeight) {
        width = newWidth;
        height = newHeight;
        if (window) {
            wresize(window, height, width);
        }
    }

    bool isVisible() const { return visible; }
    bool isFocused() const { return focused; }
};

/**
 * @brief TUI 매니저 클래스 (Singleton)
 */
class TUIManager {
private:
    static std::unique_ptr<TUIManager> instance;

    std::vector<std::unique_ptr<Widget>> widgets;
    std::map<std::string, size_t> widgetMap;  // 이름으로 위젯 찾기
    size_t focusedWidgetIndex = 0;

    UIState currentState = UIState::FILE_SELECTION;
    std::map<UIState, std::function<void()>> stateHandlers;

    std::atomic<bool> running{false};
    int screenWidth = 0;
    int screenHeight = 0;

    // Private 생성자 (Singleton)
    TUIManager();

    /**
     * @brief 화면 초기화
     */
    void initScreen();

    /**
     * @brief 화면 정리
     */
    void cleanupScreen();

    /**
     * @brief 화면 크기 업데이트
     */
    void updateScreenSize();

    /**
     * @brief 기본 UI 레이아웃 그리기
     */
    void drawLayout();

    /**
     * @brief 상태바 그리기
     */
    void drawStatusBar();

public:
    ~TUIManager();

    // Singleton 접근자
    static TUIManager& getInstance();

    // 복사/이동 금지
    TUIManager(const TUIManager&) = delete;
    TUIManager& operator=(const TUIManager&) = delete;
    TUIManager(TUIManager&&) = delete;
    TUIManager& operator=(TUIManager&&) = delete;

    /**
     * @brief TUI 초기화
     */
    void initialize();

    /**
     * @brief 메인 루프 실행
     */
    void run();

    /**
     * @brief 종료
     */
    void shutdown();

    /**
     * @brief 위젯 추가 (템플릿)
     * @tparam WidgetType 위젯 타입
     * @tparam Args 생성자 인자 타입들
     * @param name 위젯 이름
     * @param args 생성자 인자들
     * @return 생성된 위젯 포인터
     */
    template<typename WidgetType, typename... Args>
    WidgetType* addWidget(const std::string& name, Args&&... args) {
        auto widget = std::make_unique<WidgetType>(std::forward<Args>(args)...);
        WidgetType* ptr = widget.get();
        widgetMap[name] = widgets.size();
        widgets.push_back(std::move(widget));
        return ptr;
    }

    /**
     * @brief 이름으로 위젯 찾기 (템플릿)
     */
    template<typename WidgetType>
    WidgetType* getWidget(const std::string& name) {
        auto it = widgetMap.find(name);
        if (it != widgetMap.end() && it->second < widgets.size()) {
            return dynamic_cast<WidgetType*>(widgets[it->second].get());
        }
        return nullptr;
    }

    /**
     * @brief 상태 변경
     */
    void setState(UIState newState);

    /**
     * @brief 현재 상태 가져오기
     */
    UIState getState() const { return currentState; }

    /**
     * @brief 상태 핸들러 등록
     */
    void registerStateHandler(UIState state, std::function<void()> handler);

    /**
     * @brief 포커스 다음 위젯으로 이동
     */
    void focusNext();

    /**
     * @brief 포커스 이전 위젯으로 이동
     */
    void focusPrevious();

    /**
     * @brief 메시지 표시
     */
    void showMessage(const std::string& message, int duration = 2000);

    /**
     * @brief 에러 메시지 표시
     */
    void showError(const std::string& error);

    /**
     * @brief 확인 다이얼로그
     * @return true if confirmed
     */
    bool showConfirmDialog(const std::string& message);

    /**
     * @brief 입력 다이얼로그
     * @param prompt 프롬프트 메시지
     * @param defaultValue 기본값
     * @return 입력된 문자열
     */
    std::string showInputDialog(
        const std::string& prompt,
        const std::string& defaultValue = ""
    );

    /**
     * @brief 화면 새로고침
     */
    void refresh();
};

} // namespace rtspeech

#endif // TUI_MANAGER_H