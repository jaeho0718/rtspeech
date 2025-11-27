#include "FileExplorer.h"
#include "../utils/FileSystem.h"
#include <algorithm>
#include <sstream>

namespace rtspeech {

FileExplorer::FileExplorer(int x, int y, int width, int height)
    : Widget(x, y, width, height) {
    window = newwin(height, width, y, x);
    currentPath = std::filesystem::current_path();
    refreshEntries();
}

void FileExplorer::render() {
    if (!visible || !window) return;

    werase(window);

    // 테두리
    box(window, 0, 0);

    // 타이틀
    std::string title = " File Explorer ";
    wattron(window, A_BOLD);
    mvwprintw(window, 0, (width - title.length()) / 2, "%s", title.c_str());
    wattroff(window, A_BOLD);

    // 현재 경로 표시
    std::string pathStr = currentPath.string();
    if (pathStr.length() > static_cast<size_t>(width - 4)) {
        pathStr = "..." + pathStr.substr(pathStr.length() - (width - 7));
    }
    mvwprintw(window, 1, 2, "%s", pathStr.c_str());
    mvwhline(window, 2, 1, ACS_HLINE, width - 2);

    // 파일 목록 표시
    int displayY = 3;
    int maxDisplay = height - 4;

    // 스크롤 오프셋 조정
    adjustScrollPosition();

    size_t endIndex = std::min(scrollOffset + maxDisplay, entries.size());

    for (size_t i = scrollOffset; i < endIndex; ++i) {
        int lineY = displayY + (i - scrollOffset);
        const auto& entry = entries[i];

        // 선택된 항목 하이라이트
        if (i == selectedIndex) {
            if (focused) {
                wattron(window, A_REVERSE | A_BOLD);
            } else {
                wattron(window, A_REVERSE);
            }
        }

        // 아이콘과 이름
        std::string icon = getFileIcon(entry);
        std::string displayName = entry.displayName;

        // 너비 제한
        int maxNameLen = width - 15;
        if (static_cast<int>(displayName.length()) > maxNameLen) {
            displayName = displayName.substr(0, maxNameLen - 3) + "...";
        }

        mvwprintw(window, lineY, 2, "%s %s", icon.c_str(), displayName.c_str());

        // 파일 크기 (파일인 경우)
        if (!entry.isDirectory) {
            std::string sizeStr = formatFileSize(entry.size);
            mvwprintw(window, lineY, width - sizeStr.length() - 2, "%s", sizeStr.c_str());
        }

        if (i == selectedIndex) {
            wattroff(window, A_REVERSE | A_BOLD);
        }
    }

    // 스크롤바
    if (entries.size() > static_cast<size_t>(maxDisplay)) {
        int scrollbarHeight = maxDisplay;
        float scrollRatio = static_cast<float>(selectedIndex) / entries.size();
        int thumbPos = static_cast<int>(scrollRatio * scrollbarHeight);

        for (int i = 0; i < scrollbarHeight; ++i) {
            char ch = (i == thumbPos) ? '#' : '|';
            mvwaddch(window, displayY + i, width - 1, ch);
        }
    }

    wnoutrefresh(window);
}

bool FileExplorer::handleInput(int key) {
    switch (key) {
        case KEY_UP:
            moveSelection(-1);
            return true;

        case KEY_DOWN:
            moveSelection(1);
            return true;

        case KEY_PPAGE:  // Page Up
            pageMove(true);
            return true;

        case KEY_NPAGE:  // Page Down
            pageMove(false);
            return true;

        case '\n':
        case KEY_ENTER:
            if (selectedIndex < entries.size()) {
                const auto& entry = entries[selectedIndex];
                if (entry.isDirectory) {
                    navigateToDirectory(entry.path);
                } else {
                    addRecentFile(entry.path);
                    // 파일 선택 콜백 호출
                    if (fileSelectedCallback) {
                        fileSelectedCallback(entry.path);
                    }
                }
            }
            return true;

        case KEY_BACKSPACE:
        case 127:
            navigateUp();
            return true;

        case 'h':
        case 'H':
            toggleHiddenFiles();
            return true;

        default:
            return false;
    }
}

void FileExplorer::navigateToDirectory(const std::filesystem::path& dir) {
    if (!std::filesystem::is_directory(dir)) {
        return;
    }

    pathHistory.push_back(currentPath);
    currentPath = dir;
    selectedIndex = 0;
    scrollOffset = 0;
    refreshEntries();
}

void FileExplorer::navigateUp() {
    if (currentPath.has_parent_path()) {
        navigateToDirectory(currentPath.parent_path());
    }
}

std::optional<std::filesystem::path> FileExplorer::getSelectedPath() const {
    if (selectedIndex < entries.size()) {
        return entries[selectedIndex].path;
    }
    return std::nullopt;
}

std::optional<FileExplorer::FileEntry> FileExplorer::getSelectedEntry() const {
    if (selectedIndex < entries.size()) {
        return entries[selectedIndex];
    }
    return std::nullopt;
}

void FileExplorer::addExtensionFilter(
    const std::string& category,
    const std::vector<std::string>& extensions
) {
    std::set<std::string> extSet;
    for (const auto& ext : extensions) {
        extSet.insert(ext);
    }
    extensionFilters[category] = extSet;
}

void FileExplorer::setActiveFilter(const std::set<std::string>& extensions) {
    activeExtensions = extensions;
    refreshEntries();
}

void FileExplorer::clearFilters() {
    activeExtensions.clear();
    refreshEntries();
}

void FileExplorer::addRecentFile(const std::filesystem::path& path) {
    // [문제 4] STL list를 활용한 최근 파일 관리
    // - 먼저 리스트에서 path와 동일한 기존 항목을 제거 (중복 방지)
    // - path를 리스트의 맨 앞에 추가
    // - 리스트 크기가 maxRecentFiles를 초과하면 맨 뒤 요소를 제거
    /* 빈칸 (4) - 시작 */

    /* 빈칸 (4) - 끝 */
}

void FileExplorer::sortEntries(SortBy criteria, bool ascending) {
    // [문제 3] 람다 comparator를 활용한 정렬
    // - comparator 변수에 람다를 저장
    // - criteria와 ascending을 캡처
    // - FileEntry 타입의 a, b를 const 참조로 받음
    /* 빈칸 (3-1) */ {
        // 디렉터리가 먼저
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory;
        }

        bool result = false;
        switch (criteria) {
            case SortBy::NAME:
                result = a.displayName < b.displayName;
                break;
            case SortBy::SIZE:
                result = a.size < b.size;
                break;
            case SortBy::DATE:
                result = a.lastModified < b.lastModified;
                break;
            case SortBy::EXTENSION:
                result = getExtension(a.path) < getExtension(b.path);
                break;
        }

        return ascending ? result : !result;
    };

    // entries 벡터를 comparator를 사용하여 정렬
    /* 빈칸 (3-2) */
}

std::vector<FileExplorer::FileEntry> FileExplorer::search(const std::string& pattern) const {
    std::vector<FileEntry> results;

    // [문제 5] copy_if와 람다를 활용한 검색
    // - std::copy_if 알고리즘 사용
    // - std::back_inserter를 사용하여 results에 추가
    // - 람다로 조건 검사: displayName에 pattern이 포함되어 있으면 true
    //   (힌트: string::find()가 std::string::npos가 아니면 포함된 것)
    /* 빈칸 (5) - 시작 */

    /* 빈칸 (5) - 끝 */

    return results;
}

bool FileExplorer::navigateBack() {
    if (pathHistory.empty()) {
        return false;
    }

    currentPath = pathHistory.back();
    pathHistory.pop_back();
    selectedIndex = 0;
    scrollOffset = 0;
    refreshEntries();
    return true;
}

bool FileExplorer::navigateForward() {
    // 간단한 구현: 히스토리에서 앞으로 가기 위해서는 별도의 forward 스택 필요
    return false;
}

void FileExplorer::refreshEntries() {
    entries.clear();

    auto paths = FileSystem::listDirectory(currentPath, showHidden);

    for (const auto& path : paths) {
        FileEntry entry;
        entry.path = path;
        entry.displayName = path.filename().string();
        entry.isDirectory = std::filesystem::is_directory(path);
        entry.size = entry.isDirectory ? 0 : FileSystem::getFileSize(path);

        try {
            entry.lastModified = std::filesystem::last_write_time(path);
        } catch (...) {
            // 접근 불가 파일
        }

        // 필터 적용
        if (!passesFilter(entry)) {
            continue;
        }

        entries.push_back(entry);
    }

    // 정렬
    sortEntries(SortBy::NAME, true);

    // 선택 인덱스 조정
    if (selectedIndex >= entries.size()) {
        selectedIndex = entries.size() > 0 ? entries.size() - 1 : 0;
    }
}

std::string FileExplorer::formatFileSize(size_t size) {
    return FileSystem::formatFileSize(size);
}

std::string FileExplorer::getFileIcon(const FileEntry& entry) {
    if (entry.isDirectory) {
        return "[>]";
    }

    std::string ext = getExtension(entry.path);
    if (ext == "mp3" || ext == "wav" || ext == "m4a" ||
        ext == "flac" || ext == "ogg" || ext == "aac") {
        return "♫ ";
    }

    return "  ";
}

std::string FileExplorer::getExtension(const std::filesystem::path& path) {
    return FileSystem::getExtension(path);
}

bool FileExplorer::passesFilter(const FileEntry& entry) const {
    if (entry.isDirectory) {
        return true;  // 디렉터리는 항상 표시
    }

    if (activeExtensions.empty()) {
        return true;  // 필터 없으면 모두 표시
    }

    std::string ext = "." + getExtension(entry.path);
    return activeExtensions.find(ext) != activeExtensions.end();
}

void FileExplorer::adjustScrollPosition() {
    int maxDisplay = height - 4;

    // 선택된 항목이 보이도록 스크롤 조정
    if (selectedIndex < scrollOffset) {
        scrollOffset = selectedIndex;
    } else if (selectedIndex >= scrollOffset + maxDisplay) {
        scrollOffset = selectedIndex - maxDisplay + 1;
    }
}

void FileExplorer::moveSelection(int delta) {
    if (entries.empty()) return;

    int newIndex = static_cast<int>(selectedIndex) + delta;

    if (newIndex < 0) {
        newIndex = 0;
    } else if (newIndex >= static_cast<int>(entries.size())) {
        newIndex = entries.size() - 1;
    }

    selectedIndex = static_cast<size_t>(newIndex);
}

void FileExplorer::pageMove(bool up) {
    int maxDisplay = height - 4;
    int delta = up ? -maxDisplay : maxDisplay;
    moveSelection(delta);
}

} // namespace rtspeech