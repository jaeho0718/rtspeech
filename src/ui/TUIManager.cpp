#include "TUIManager.h"
#include <algorithm>
#include <iostream>
#include <thread>
#include <chrono>

namespace rtspeech {

// 싱글톤 인스턴스
std::unique_ptr<TUIManager> TUIManager::instance = nullptr;

TUIManager::TUIManager() {
    // Private 생성자
}

TUIManager::~TUIManager() {
    cleanupScreen();
}

TUIManager& TUIManager::getInstance() {
    if (!instance) {
        instance = std::unique_ptr<TUIManager>(new TUIManager());
    }
    return *instance;
}

void TUIManager::initialize() {
    initScreen();
    updateScreenSize();
}

void TUIManager::initScreen() {
    initscr();              // ncurses 초기화
    cbreak();               // 라인 버퍼링 비활성화
    noecho();               // 키 입력 에코 비활성화
    keypad(stdscr, TRUE);   // 특수 키 활성화
    curs_set(0);            // 커서 숨기기

    // 색상 지원 확인
    if (has_colors()) {
        start_color();
        use_default_colors();

        // 색상 쌍 정의
        init_pair(1, COLOR_WHITE, -1);
        init_pair(2, COLOR_GREEN, -1);
        init_pair(3, COLOR_YELLOW, -1);
        init_pair(4, COLOR_RED, -1);
        init_pair(5, COLOR_CYAN, -1);
    }

    // 타임아웃 설정 (논블로킹 입력)
    timeout(100);

    running.store(true);
}

void TUIManager::cleanupScreen() {
    if (running.load()) {
        endwin();
        running.store(false);
    }
}

void TUIManager::updateScreenSize() {
    getmaxyx(stdscr, screenHeight, screenWidth);
}

void TUIManager::run() {
    while (running.load()) {
        // 화면 크기 변경 확인
        updateScreenSize();

        // 화면 지우기
        erase();

        // 레이아웃 그리기
        drawLayout();

        // 상태바 그리기
        drawStatusBar();

        // stdscr 먼저 새로고침 (배경)
        wnoutrefresh(stdscr);

        // 모든 위젯 렌더링 (위에 그려짐)
        for (auto& widget : widgets) {
            if (widget && widget->isVisible()) {
                widget->render();
            }
        }

        // 모든 변경사항 화면에 반영
        doupdate();

        // 키 입력 처리
        int ch = getch();
        if (ch != ERR) {
            if (ch == 'Q' || ch == 'q') {
                shutdown();
                break;
            } else if (ch == '\t') {  // Tab
                focusNext();
            } else if (ch == KEY_BTAB) {  // Shift+Tab
                focusPrevious();
            } else {
                // 현재 포커스된 위젯에 전달
                if (focusedWidgetIndex < widgets.size()) {
                    widgets[focusedWidgetIndex]->handleInput(ch);
                }
            }
        }

        // 현재 상태 핸들러 실행
        auto it = stateHandlers.find(currentState);
        if (it != stateHandlers.end() && it->second) {
            it->second();
        }
    }
}

void TUIManager::shutdown() {
    running.store(false);
}

void TUIManager::drawLayout() {
    // 타이틀 바
    attron(A_BOLD);
    mvprintw(0, (screenWidth - 40) / 2, "RTSpeech - Speech to Text Converter");
    attroff(A_BOLD);

    // 구분선
    for (int i = 0; i < screenWidth; ++i) {
        mvaddch(1, i, ACS_HLINE);
    }
}

void TUIManager::drawStatusBar() {
    int statusY = screenHeight - 1;

    // 상태바 배경
    attron(A_REVERSE);
    for (int i = 0; i < screenWidth; ++i) {
        mvaddch(statusY, i, ' ');
    }

    // 단축키 표시
    const char* helpText = "[F1] Help  [Tab] Next  [Q] Quit";
    mvprintw(statusY, 2, "%s", helpText);

    // 상태 표시
    std::string stateStr;
    switch (currentState) {
        case UIState::FILE_SELECTION:
            stateStr = "FILE SELECTION";
            break;
        case UIState::LANGUAGE_SELECTION:
            stateStr = "LANGUAGE SELECTION";
            break;
        case UIState::PROCESSING:
            stateStr = "PROCESSING";
            break;
        case UIState::SAVE_DIALOG:
            stateStr = "SAVE DIALOG";
            break;
        case UIState::COMPLETED:
            stateStr = "COMPLETED";
            break;
        case UIState::ERROR:
            stateStr = "ERROR";
            break;
    }

    mvprintw(statusY, screenWidth - stateStr.length() - 2, "%s", stateStr.c_str());

    attroff(A_REVERSE);
}

void TUIManager::setState(UIState newState) {
    currentState = newState;
}

void TUIManager::registerStateHandler(UIState state, std::function<void()> handler) {
    stateHandlers[state] = handler;
}

void TUIManager::focusNext() {
    if (widgets.empty()) return;

    // 현재 위젯 포커스 해제
    if (focusedWidgetIndex < widgets.size()) {
        widgets[focusedWidgetIndex]->setFocus(false);
    }

    // 다음 보이는 위젯 찾기
    size_t startIndex = focusedWidgetIndex;
    do {
        focusedWidgetIndex = (focusedWidgetIndex + 1) % widgets.size();

        if (widgets[focusedWidgetIndex]->isVisible()) {
            widgets[focusedWidgetIndex]->setFocus(true);
            break;
        }
    } while (focusedWidgetIndex != startIndex);
}

void TUIManager::focusPrevious() {
    if (widgets.empty()) return;

    // 현재 위젯 포커스 해제
    if (focusedWidgetIndex < widgets.size()) {
        widgets[focusedWidgetIndex]->setFocus(false);
    }

    // 이전 보이는 위젯 찾기
    size_t startIndex = focusedWidgetIndex;
    do {
        if (focusedWidgetIndex == 0) {
            focusedWidgetIndex = widgets.size() - 1;
        } else {
            focusedWidgetIndex--;
        }

        if (widgets[focusedWidgetIndex]->isVisible()) {
            widgets[focusedWidgetIndex]->setFocus(true);
            break;
        }
    } while (focusedWidgetIndex != startIndex);
}

void TUIManager::showMessage(const std::string& message, int duration) {
    // 간단한 메시지 박스
    int msgWidth = std::min(static_cast<int>(message.length()) + 4, screenWidth - 4);
    int msgHeight = 5;
    int msgY = (screenHeight - msgHeight) / 2;
    int msgX = (screenWidth - msgWidth) / 2;

    WINDOW* msgWin = newwin(msgHeight, msgWidth, msgY, msgX);
    box(msgWin, 0, 0);

    mvwprintw(msgWin, 2, (msgWidth - message.length()) / 2, "%s", message.c_str());
    wrefresh(msgWin);

    // 잠시 대기
    std::this_thread::sleep_for(std::chrono::milliseconds(duration));

    delwin(msgWin);
}

void TUIManager::showError(const std::string& error) {
    int msgWidth = std::min(static_cast<int>(error.length()) + 4, screenWidth - 4);
    int msgHeight = 7;
    int msgY = (screenHeight - msgHeight) / 2;
    int msgX = (screenWidth - msgWidth) / 2;

    WINDOW* errWin = newwin(msgHeight, msgWidth, msgY, msgX);

    wattron(errWin, COLOR_PAIR(4));  // Red
    box(errWin, 0, 0);

    mvwprintw(errWin, 1, (msgWidth - 5) / 2, "ERROR");
    mvwprintw(errWin, 3, 2, "%s", error.c_str());
    mvwprintw(errWin, 5, (msgWidth - 18) / 2, "Press any key...");

    wattroff(errWin, COLOR_PAIR(4));
    wrefresh(errWin);

    // 키 입력 대기
    nodelay(stdscr, FALSE);
    getch();
    nodelay(stdscr, TRUE);

    delwin(errWin);
}

bool TUIManager::showConfirmDialog(const std::string& message) {
    int msgWidth = std::min(static_cast<int>(message.length()) + 4, screenWidth - 4);
    int msgHeight = 7;
    int msgY = (screenHeight - msgHeight) / 2;
    int msgX = (screenWidth - msgWidth) / 2;

    WINDOW* confirmWin = newwin(msgHeight, msgWidth, msgY, msgX);
    box(confirmWin, 0, 0);

    mvwprintw(confirmWin, 2, (msgWidth - message.length()) / 2, "%s", message.c_str());
    mvwprintw(confirmWin, 4, (msgWidth - 20) / 2, "[Y] Yes    [N] No");

    wrefresh(confirmWin);

    // 키 입력 대기
    nodelay(stdscr, FALSE);
    int ch = getch();
    nodelay(stdscr, TRUE);

    delwin(confirmWin);

    return (ch == 'y' || ch == 'Y');
}

std::string TUIManager::showInputDialog(
    const std::string& prompt,
    const std::string& defaultValue
) {
    int dlgWidth = 60;
    int dlgHeight = 7;
    int dlgY = (screenHeight - dlgHeight) / 2;
    int dlgX = (screenWidth - dlgWidth) / 2;

    WINDOW* inputWin = newwin(dlgHeight, dlgWidth, dlgY, dlgX);
    box(inputWin, 0, 0);

    mvwprintw(inputWin, 1, 2, "%s", prompt.c_str());

    // 입력 필드
    int inputY = 3;
    int inputX = 2;
    int inputWidth = dlgWidth - 4;

    mvwhline(inputWin, inputY, inputX, '_', inputWidth);

    std::string input = defaultValue;
    size_t cursorPos = input.length();

    echo();
    curs_set(1);

    while (true) {
        // 입력 표시
        mvwhline(inputWin, inputY, inputX, ' ', inputWidth);
        mvwprintw(inputWin, inputY, inputX, "%s", input.c_str());
        wmove(inputWin, inputY, inputX + cursorPos);
        wrefresh(inputWin);

        int ch = wgetch(inputWin);

        if (ch == '\n' || ch == KEY_ENTER) {
            break;
        } else if (ch == 27) {  // ESC
            input.clear();
            break;
        } else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
            if (cursorPos > 0) {
                input.erase(cursorPos - 1, 1);
                cursorPos--;
            }
        } else if (ch >= 32 && ch < 127) {
            if (input.length() < static_cast<size_t>(inputWidth - 1)) {
                input.insert(cursorPos, 1, static_cast<char>(ch));
                cursorPos++;
            }
        } else if (ch == KEY_LEFT && cursorPos > 0) {
            cursorPos--;
        } else if (ch == KEY_RIGHT && cursorPos < input.length()) {
            cursorPos++;
        }
    }

    noecho();
    curs_set(0);

    delwin(inputWin);
    return input;
}

void TUIManager::refresh() {
    ::refresh();
}

} // namespace rtspeech