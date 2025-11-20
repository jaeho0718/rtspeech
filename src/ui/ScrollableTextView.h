#ifndef SCROLLABLE_TEXT_VIEW_H
#define SCROLLABLE_TEXT_VIEW_H

#include "TUIManager.h"
#include "../utils/Observer.h"
#include "../core/TranscriptionManager.h"
#include <deque>
#include <string>
#include <sstream>
#include <fstream>
#include <regex>
#include <algorithm>

namespace rtspeech {

/**
 * @brief 스크롤 가능한 텍스트 뷰 위젯
 */
class ScrollableTextView : public Widget,
                           public IObserver<TranscriptionResult<>> {
private:
    std::deque<std::string> lines;
    size_t maxLines = 1000;  // 최대 라인 수
    size_t scrollOffset = 0;  // 현재 스크롤 위치
    size_t visibleLines = 0;  // 화면에 보이는 라인 수

    // 스크롤 설정
    bool autoScroll = true;  // 자동 스크롤
    bool wordWrap = true;    // 단어 줄바꿈
    size_t tabWidth = 4;     // 탭 너비

    // 검색 기능
    std::string searchPattern;
    std::vector<size_t> searchResults;
    size_t currentSearchIndex = 0;

    // 색상 설정
    bool syntaxHighlight = false;
    std::map<std::string, int> highlightRules;

public:
    /**
     * @brief 생성자
     */
    ScrollableTextView(int x, int y, int width, int height)
        : Widget(x, y, width, height) {
        window = newwin(height, width, y, x);
        visibleLines = height - 2;  // 테두리 제외
        setupHighlightRules();
    }

    /**
     * @brief 텍스트 추가
     * @param text 추가할 텍스트
     */
    void appendText(const std::string& text) {
        if (text.empty()) return;

        // 줄바꿈으로 분리
        std::istringstream stream(text);
        std::string line;

        while (std::getline(stream, line)) {
            if (wordWrap) {
                wrapAndAddLine(line);
            } else {
                addLine(line);
            }
        }

        // 자동 스크롤
        if (autoScroll) {
            scrollToBottom();
        }
    }

    /**
     * @brief 라인 추가 (내부)
     */
    void addLine(const std::string& line) {
        lines.push_back(line);

        // 최대 라인 수 제한
        while (lines.size() > maxLines) {
            lines.pop_front();
            if (scrollOffset > 0) scrollOffset--;
        }
    }

    /**
     * @brief 텍스트 클리어
     */
    void clear() {
        lines.clear();
        scrollOffset = 0;
        searchResults.clear();
        currentSearchIndex = 0;
    }

    /**
     * @brief TranscriptionResult 업데이트 (Observer 패턴)
     */
    void onUpdate(const TranscriptionResult<>& result) override {
        for (const auto& segment : result.getSegments()) {
            std::stringstream ss;
            ss << "[" << formatTime(segment.startTime) << "] ";
            ss << segment.text;
            appendText(ss.str());
        }
    }

    /**
     * @brief 렌더링
     */
    void render() override {
        if (!visible || !window) return;

        werase(window);

        // 테두리 그리기
        box(window, 0, 0);

        // 제목 표시
        std::string title = " Transcription Output ";
        int titleX = (width - title.length()) / 2;
        mvwprintw(window, 0, titleX, "%s", title.c_str());

        // 텍스트 라인 그리기
        drawTextLines();

        // 스크롤바 그리기
        drawScrollbar();

        // 상태 표시
        drawStatusLine();

        wnoutrefresh(window);
    }

    /**
     * @brief 키 입력 처리
     */
    bool handleInput(int key) override {
        switch (key) {
            case KEY_UP:
                scrollUp();
                return true;

            case KEY_DOWN:
                scrollDown();
                return true;

            case KEY_PPAGE:  // Page Up
                pageUp();
                return true;

            case KEY_NPAGE:  // Page Down
                pageDown();
                return true;

            case KEY_HOME:
                scrollToTop();
                return true;

            case KEY_END:
                scrollToBottom();
                return true;

            case '/':  // 검색
                startSearch();
                return true;

            case 'n':  // 다음 검색 결과
                findNext();
                return true;

            case 'N':  // 이전 검색 결과
                findPrevious();
                return true;

            case 'a':  // 자동 스크롤 토글
                toggleAutoScroll();
                return true;

            case 'w':  // 줄바꿈 토글
                toggleWordWrap();
                return true;

            default:
                return false;
        }
    }

    /**
     * @brief 위로 스크롤
     */
    void scrollUp(size_t lines = 1) {
        if (scrollOffset >= lines) {
            scrollOffset -= lines;
        } else {
            scrollOffset = 0;
        }
        autoScroll = false;  // 수동 스크롤 시 자동 스크롤 해제
    }

    /**
     * @brief 아래로 스크롤
     */
    void scrollDown(size_t lines = 1) {
        size_t maxScroll = getMaxScrollOffset();
        if (scrollOffset + lines <= maxScroll) {
            scrollOffset += lines;
        } else {
            scrollOffset = maxScroll;
        }
    }

    /**
     * @brief 페이지 위로
     */
    void pageUp() {
        scrollUp(visibleLines - 1);
    }

    /**
     * @brief 페이지 아래로
     */
    void pageDown() {
        scrollDown(visibleLines - 1);
    }

    /**
     * @brief 맨 위로
     */
    void scrollToTop() {
        scrollOffset = 0;
        autoScroll = false;
    }

    /**
     * @brief 맨 아래로
     */
    void scrollToBottom() {
        scrollOffset = getMaxScrollOffset();
        autoScroll = true;
    }

    /**
     * @brief 자동 스크롤 토글
     */
    void toggleAutoScroll() {
        autoScroll = !autoScroll;
        if (autoScroll) {
            scrollToBottom();
        }
    }

    /**
     * @brief 줄바꿈 토글
     */
    void toggleWordWrap() {
        wordWrap = !wordWrap;
        // 텍스트 재구성 필요
        rebuildLines();
    }

    /**
     * @brief 검색 시작
     */
    void startSearch() {
        // 실제 구현에서는 입력 다이얼로그 필요
        // 여기서는 간단한 예제만
        searchPattern = "test";  // 예제
        performSearch();
    }

    /**
     * @brief 다음 검색 결과
     */
    void findNext() {
        if (searchResults.empty()) return;

        currentSearchIndex = (currentSearchIndex + 1) % searchResults.size();
        scrollToLine(searchResults[currentSearchIndex]);
    }

    /**
     * @brief 이전 검색 결과
     */
    void findPrevious() {
        if (searchResults.empty()) return;

        if (currentSearchIndex == 0) {
            currentSearchIndex = searchResults.size() - 1;
        } else {
            currentSearchIndex--;
        }
        scrollToLine(searchResults[currentSearchIndex]);
    }

    /**
     * @brief 특정 라인으로 스크롤
     */
    void scrollToLine(size_t lineIndex) {
        if (lineIndex < lines.size()) {
            // 라인을 화면 중앙에 위치
            size_t targetOffset = lineIndex - visibleLines / 2;
            scrollOffset = std::min(targetOffset, getMaxScrollOffset());
            autoScroll = false;
        }
    }

    /**
     * @brief 파일로 내보내기
     */
    void exportToFile(const std::filesystem::path& path) const {
        std::ofstream file(path);
        for (const auto& line : lines) {
            file << line << "\n";
        }
    }

private:
    /**
     * @brief 최대 스크롤 오프셋
     */
    size_t getMaxScrollOffset() const {
        if (lines.size() <= visibleLines) return 0;
        return lines.size() - visibleLines;
    }

    /**
     * @brief 텍스트 라인 그리기
     */
    void drawTextLines() {
        size_t startLine = scrollOffset;
        size_t endLine = std::min(startLine + visibleLines, lines.size());

        for (size_t i = startLine; i < endLine; ++i) {
            int y = 1 + (i - startLine);
            std::string displayLine = prepareDisplayLine(lines[i]);

            // 검색 결과 하이라이트
            if (isSearchResult(i)) {
                wattron(window, A_REVERSE);
            }

            mvwprintw(window, y, 1, "%s", displayLine.c_str());

            if (isSearchResult(i)) {
                wattroff(window, A_REVERSE);
            }
        }
    }

    /**
     * @brief 스크롤바 그리기
     */
    void drawScrollbar() {
        if (lines.size() <= visibleLines) return;

        int scrollbarHeight = visibleLines;
        float scrollRatio = static_cast<float>(scrollOffset) / getMaxScrollOffset();
        int thumbPosition = static_cast<int>(scrollRatio * (scrollbarHeight - 1));

        for (int i = 0; i < scrollbarHeight; ++i) {
            char scrollChar = (i == thumbPosition) ? '#' : '|';
            mvwaddch(window, i + 1, width - 1, scrollChar);
        }
    }

    /**
     * @brief 상태 라인 그리기
     */
    void drawStatusLine() {
        std::stringstream status;
        status << " Lines: " << lines.size();
        status << " | Pos: " << (scrollOffset + 1) << "-"
               << std::min(scrollOffset + visibleLines, lines.size());

        if (autoScroll) status << " | AUTO";
        if (!searchPattern.empty()) {
            status << " | Search: " << searchPattern;
            if (!searchResults.empty()) {
                status << " (" << (currentSearchIndex + 1) << "/"
                       << searchResults.size() << ")";
            }
        }

        std::string statusStr = status.str();
        mvwprintw(window, height - 1, 1, "%s", statusStr.c_str());
    }

    /**
     * @brief 표시용 라인 준비
     */
    std::string prepareDisplayLine(const std::string& line) const {
        std::string result = line;

        // 탭을 공백으로 변환
        size_t pos = 0;
        while ((pos = result.find('\t', pos)) != std::string::npos) {
            result.replace(pos, 1, std::string(tabWidth, ' '));
            pos += tabWidth;
        }

        // 너비 제한
        if (result.length() > static_cast<size_t>(width - 3)) {
            result = result.substr(0, width - 3);
        }

        return result;
    }

    /**
     * @brief 줄바꿈 처리
     */
    void wrapAndAddLine(const std::string& text) {
        if (text.length() <= static_cast<size_t>(width - 3)) {
            addLine(text);
            return;
        }

        // 단어 단위 줄바꿈
        size_t maxWidth = width - 3;
        size_t start = 0;

        while (start < text.length()) {
            size_t end = std::min(start + maxWidth, text.length());

            // 단어 경계 찾기
            if (end < text.length() && text[end] != ' ') {
                size_t lastSpace = text.find_last_of(" ", end);
                if (lastSpace != std::string::npos && lastSpace > start) {
                    end = lastSpace;
                }
            }

            addLine(text.substr(start, end - start));
            start = end;

            // 공백 건너뛰기
            while (start < text.length() && text[start] == ' ') {
                start++;
            }
        }
    }

    /**
     * @brief 라인 재구성
     */
    void rebuildLines() {
        std::vector<std::string> oldLines(lines.begin(), lines.end());
        lines.clear();

        for (const auto& line : oldLines) {
            if (wordWrap) {
                wrapAndAddLine(line);
            } else {
                addLine(line);
            }
        }
    }

    /**
     * @brief 검색 수행
     */
    void performSearch() {
        searchResults.clear();
        if (searchPattern.empty()) return;

        std::regex pattern(searchPattern, std::regex_constants::icase);

        for (size_t i = 0; i < lines.size(); ++i) {
            if (std::regex_search(lines[i], pattern)) {
                searchResults.push_back(i);
            }
        }

        if (!searchResults.empty()) {
            currentSearchIndex = 0;
            scrollToLine(searchResults[0]);
        }
    }

    /**
     * @brief 검색 결과 확인
     */
    bool isSearchResult(size_t lineIndex) const {
        return std::find(searchResults.begin(), searchResults.end(), lineIndex)
               != searchResults.end();
    }

    /**
     * @brief 하이라이트 규칙 설정
     */
    void setupHighlightRules() {
        // 시간 표시 하이라이트
        highlightRules["\\[\\d{2}:\\d{2}\\]"] = COLOR_CYAN;

        // 에러 메시지
        highlightRules["error|Error|ERROR"] = COLOR_RED;

        // 경고 메시지
        highlightRules["warning|Warning|WARNING"] = COLOR_YELLOW;
    }

    /**
     * @brief 시간 포맷
     */
    static std::string formatTime(float seconds) {
        int mins = static_cast<int>(seconds) / 60;
        int secs = static_cast<int>(seconds) % 60;
        char buffer[10];
        snprintf(buffer, sizeof(buffer), "%02d:%02d", mins, secs);
        return buffer;
    }
};

} // namespace rtspeech

#endif // SCROLLABLE_TEXT_VIEW_H