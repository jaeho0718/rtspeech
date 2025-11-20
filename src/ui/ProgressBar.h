#ifndef PROGRESS_BAR_H
#define PROGRESS_BAR_H

#include "TUIManager.h"
#include <string>
#include <algorithm>
#include <chrono>
#include <sstream>
#include <iomanip>

namespace rtspeech {

/**
 * @brief 진행바 위젯 (템플릿)
 * @tparam ValueType 값 타입 (기본: float)
 */
template<typename ValueType = float>
class ProgressBar : public Widget {
private:
    ValueType currentValue;
    ValueType minValue;
    ValueType maxValue;
    std::string label;
    std::string valueFormat;

    // 스타일 설정
    char fillChar = '#';
    char emptyChar = '-';
    char borderChar = '|';

    // 애니메이션
    bool animated = true;
    std::chrono::steady_clock::time_point lastUpdate;
    ValueType targetValue;
    ValueType animationSpeed = 0.1;  // 0 ~ 1

    // 색상
    bool useColors = true;
    int progressColor = COLOR_GREEN;
    int borderColor = COLOR_WHITE;

public:
    /**
     * @brief 생성자
     */
    ProgressBar(int x, int y, int width, int height,
                ValueType min = 0, ValueType max = 100)
        : Widget(x, y, width, height),
          currentValue(min), minValue(min), maxValue(max),
          targetValue(min) {
        window = newwin(height, width, y, x);
        lastUpdate = std::chrono::steady_clock::now();
    }

    /**
     * @brief 값 설정
     * @param value 새 값
     */
    void setValue(ValueType value) {
        value = std::clamp(value, minValue, maxValue);

        if (animated) {
            targetValue = value;
        } else {
            currentValue = value;
        }
    }

    /**
     * @brief 현재 값 가져오기
     */
    ValueType getValue() const {
        return currentValue;
    }

    /**
     * @brief 범위 설정
     */
    void setRange(ValueType min, ValueType max) {
        minValue = min;
        maxValue = max;
        currentValue = std::clamp(currentValue, minValue, maxValue);
    }

    /**
     * @brief 레이블 설정
     */
    void setLabel(const std::string& text) {
        label = text;
    }

    /**
     * @brief 스타일 설정
     */
    void setStyle(char fill, char empty, char border) {
        fillChar = fill;
        emptyChar = empty;
        borderChar = border;
    }

    /**
     * @brief 애니메이션 설정
     */
    void setAnimated(bool enable, ValueType speed = 0.1) {
        animated = enable;
        animationSpeed = speed;
    }

    /**
     * @brief 렌더링
     */
    void render() override {
        if (!visible || !window) return;

        // 애니메이션 업데이트
        if (animated) {
            updateAnimation();
        }

        werase(window);

        // 테두리 그리기
        if (useColors) wattron(window, COLOR_PAIR(borderColor));
        box(window, 0, 0);
        if (useColors) wattroff(window, COLOR_PAIR(borderColor));

        // 레이블 그리기
        if (!label.empty()) {
            int labelY = 0;
            int labelX = (width - label.length()) / 2;
            mvwprintw(window, labelY, labelX, "%s", label.c_str());
        }

        // 진행바 그리기
        drawProgressBar();

        // 퍼센트 표시
        drawPercentage();

        wnoutrefresh(window);
    }

    /**
     * @brief 키 입력 처리
     */
    bool handleInput(int key) override {
        // 진행바는 일반적으로 키 입력을 처리하지 않음
        return false;
    }

    /**
     * @brief 진행률 가져오기 (0.0 ~ 1.0)
     */
    float getProgress() const {
        if (maxValue == minValue) return 0.0f;
        return static_cast<float>(currentValue - minValue) /
               static_cast<float>(maxValue - minValue);
    }

    /**
     * @brief 남은 시간 계산 (추정)
     * @param startTime 시작 시간
     * @return 남은 시간 (초)
     */
    template<typename TimePoint>
    std::chrono::seconds estimateTimeRemaining(const TimePoint& startTime) const {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - startTime);

        float progress = getProgress();
        if (progress <= 0.0f) return std::chrono::seconds(0);

        float totalEstimate = elapsed.count() / progress;
        float remaining = totalEstimate - elapsed.count();

        return std::chrono::seconds(static_cast<long>(remaining));
    }

    /**
     * @brief 완료 여부
     */
    bool isComplete() const {
        return currentValue >= maxValue;
    }

    /**
     * @brief 리셋
     */
    void reset() {
        currentValue = minValue;
        targetValue = minValue;
        label.clear();
    }

private:
    /**
     * @brief 애니메이션 업데이트
     */
    void updateAnimation() {
        if (currentValue == targetValue) return;

        auto now = std::chrono::steady_clock::now();
        auto deltaTime = std::chrono::duration<float>(now - lastUpdate).count();
        lastUpdate = now;

        ValueType diff = targetValue - currentValue;
        ValueType step = diff * animationSpeed * deltaTime * 10;

        if (std::abs(static_cast<double>(diff)) < 0.01) {
            currentValue = targetValue;
        } else {
            currentValue += step;
        }
    }

    /**
     * @brief 진행바 그리기
     */
    void drawProgressBar() {
        int barY = height / 2;
        int barWidth = width - 4;  // 테두리 고려
        float progress = getProgress();
        int fillWidth = static_cast<int>(barWidth * progress);

        // 진행바 배경
        mvwhline(window, barY, 2, emptyChar, barWidth);

        // 진행바 채우기
        if (fillWidth > 0) {
            if (useColors) wattron(window, COLOR_PAIR(progressColor));

            for (int i = 0; i < fillWidth; ++i) {
                mvwaddch(window, barY, 2 + i, fillChar);
            }

            if (useColors) wattroff(window, COLOR_PAIR(progressColor));
        }
    }

    /**
     * @brief 퍼센트 표시
     */
    void drawPercentage() {
        float progress = getProgress();
        int percent = static_cast<int>(progress * 100);

        std::stringstream ss;
        ss << std::setw(3) << percent << "%";

        int percentY = height - 1;
        int percentX = width - 6;

        mvwprintw(window, percentY, percentX, "%s", ss.str().c_str());

        // 값 표시 (옵션)
        if (!valueFormat.empty()) {
            std::stringstream valueStr;
            valueStr << currentValue << "/" << maxValue;
            mvwprintw(window, percentY, 2, "%s", valueStr.str().c_str());
        }
    }
};

/**
 * @brief 특수화: 시간 진행바
 */
template<>
class ProgressBar<std::chrono::seconds> : public Widget {
private:
    std::chrono::seconds currentTime;
    std::chrono::seconds totalTime;
    std::string label;

public:
    ProgressBar(int x, int y, int width, int height)
        : Widget(x, y, width, height),
          currentTime(0), totalTime(0) {
        window = newwin(height, width, y, x);
    }

    void setTime(std::chrono::seconds current, std::chrono::seconds total) {
        currentTime = current;
        totalTime = total;
    }

    void render() override {
        if (!visible || !window) return;

        werase(window);
        box(window, 0, 0);

        // 시간 형식으로 표시
        auto formatTime = [](std::chrono::seconds s) {
            int hours = s.count() / 3600;
            int minutes = (s.count() % 3600) / 60;
            int seconds = s.count() % 60;

            char buffer[20];
            if (hours > 0) {
                snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d",
                        hours, minutes, seconds);
            } else {
                snprintf(buffer, sizeof(buffer), "%02d:%02d",
                        minutes, seconds);
            }
            return std::string(buffer);
        };

        std::string timeStr = formatTime(currentTime) + " / " + formatTime(totalTime);
        mvwprintw(window, 1, 2, "%s", timeStr.c_str());

        // 진행바
        float progress = totalTime.count() > 0 ?
            static_cast<float>(currentTime.count()) / totalTime.count() : 0.0f;

        int barWidth = width - 4;
        int fillWidth = static_cast<int>(barWidth * progress);

        mvwhline(window, 2, 2, '-', barWidth);
        for (int i = 0; i < fillWidth; ++i) {
            mvwaddch(window, 2, 2 + i, '#');
        }

        wnoutrefresh(window);
    }

    bool handleInput(int key) override {
        return false;
    }
};

} // namespace rtspeech

#endif // PROGRESS_BAR_H