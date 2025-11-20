#ifndef FILE_EXPLORER_H
#define FILE_EXPLORER_H

#include "TUIManager.h"
#include <filesystem>
#include <vector>
#include <map>
#include <list>
#include <optional>
#include <algorithm>
#include <set>
#include <functional>

namespace rtspeech {

/**
 * @brief 파일 탐색기 위젯
 * STL 컨테이너 활용 예제
 */
class FileExplorer : public Widget {
public:
    struct FileEntry {
        std::filesystem::path path;
        std::string displayName;
        bool isDirectory;
        size_t size;
        std::filesystem::file_time_type lastModified;

        // 정렬을 위한 연산자
        bool operator<(const FileEntry& other) const {
            if (isDirectory != other.isDirectory) {
                return isDirectory;  // 디렉터리가 먼저
            }
            return displayName < other.displayName;
        }
    };

private:
    std::filesystem::path currentPath;
    std::vector<FileEntry> entries;
    std::map<std::string, std::set<std::string>> extensionFilters;
    std::list<std::filesystem::path> recentFiles;  // 최근 파일 목록
    std::vector<std::filesystem::path> pathHistory;  // 경로 히스토리

    size_t selectedIndex = 0;
    size_t scrollOffset = 0;
    size_t maxRecentFiles = 10;
    bool showHidden = false;

    // 현재 적용된 필터
    std::set<std::string> activeExtensions;

    // 파일 선택 콜백
    std::function<void(const std::filesystem::path&)> fileSelectedCallback;

public:
    /**
     * @brief 생성자
     */
    FileExplorer(int x, int y, int width, int height);

    /**
     * @brief 렌더링
     */
    void render() override;

    /**
     * @brief 키 입력 처리
     */
    bool handleInput(int key) override;

    /**
     * @brief 디렉터리 이동
     * @param dir 이동할 디렉터리
     */
    void navigateToDirectory(const std::filesystem::path& dir);

    /**
     * @brief 상위 디렉터리로 이동
     */
    void navigateUp();

    /**
     * @brief 선택된 파일/디렉터리 가져오기
     * @return 선택된 경로 (없으면 nullopt)
     */
    std::optional<std::filesystem::path> getSelectedPath() const;

    /**
     * @brief 선택된 파일 정보 가져오기
     * @return 파일 정보 (없으면 nullopt)
     */
    std::optional<FileEntry> getSelectedEntry() const;

    /**
     * @brief 확장자 필터 설정
     * @param category 카테고리 이름
     * @param extensions 확장자 목록
     */
    void addExtensionFilter(
        const std::string& category,
        const std::vector<std::string>& extensions
    );

    /**
     * @brief 필터 활성화
     * @param extensions 활성화할 확장자들
     */
    void setActiveFilter(const std::set<std::string>& extensions);

    /**
     * @brief 모든 필터 제거
     */
    void clearFilters();

    /**
     * @brief 최근 파일 추가
     * @param path 추가할 파일 경로
     */
    void addRecentFile(const std::filesystem::path& path);

    /**
     * @brief 최근 파일 목록 가져오기
     * @return 최근 파일 목록
     */
    const std::list<std::filesystem::path>& getRecentFiles() const {
        return recentFiles;
    }

    /**
     * @brief 숨김 파일 표시 토글
     */
    void toggleHiddenFiles() {
        showHidden = !showHidden;
        refreshEntries();
    }

    /**
     * @brief 파일 선택 콜백 설정
     * @param callback 파일이 선택되었을 때 호출될 콜백
     */
    void setFileSelectedCallback(std::function<void(const std::filesystem::path&)> callback) {
        fileSelectedCallback = callback;
    }

    /**
     * @brief 정렬 기준 설정
     */
    enum class SortBy {
        NAME,
        SIZE,
        DATE,
        EXTENSION
    };

    void sortEntries(SortBy criteria, bool ascending = true);

    /**
     * @brief 검색 (람다와 알고리즘 활용)
     * @param pattern 검색 패턴
     * @return 매칭되는 파일 목록
     */
    std::vector<FileEntry> search(const std::string& pattern) const;

    /**
     * @brief 경로 히스토리에서 뒤로 가기
     */
    bool navigateBack();

    /**
     * @brief 경로 히스토리에서 앞으로 가기
     */
    bool navigateForward();

private:
    /**
     * @brief 엔트리 목록 새로고침
     */
    void refreshEntries();

    /**
     * @brief 파일 크기를 읽기 쉬운 형식으로 변환
     * @param size 바이트 단위 크기
     * @return 형식화된 문자열
     */
    static std::string formatFileSize(size_t size);

    /**
     * @brief 파일 아이콘 가져오기
     * @param entry 파일 엔트리
     * @return 아이콘 문자열
     */
    static std::string getFileIcon(const FileEntry& entry);

    /**
     * @brief 확장자 추출
     * @param path 파일 경로
     * @return 확장자 (소문자)
     */
    static std::string getExtension(const std::filesystem::path& path);

    /**
     * @brief 필터 적용 확인
     * @param entry 확인할 엔트리
     * @return true if passes filter
     */
    bool passesFilter(const FileEntry& entry) const;

    /**
     * @brief 스크롤 위치 조정
     */
    void adjustScrollPosition();

    /**
     * @brief 선택 이동
     * @param delta 이동량 (양수: 아래, 음수: 위)
     */
    void moveSelection(int delta);

    /**
     * @brief 페이지 단위 이동
     * @param up true면 위로, false면 아래로
     */
    void pageMove(bool up);
};

} // namespace rtspeech

#endif // FILE_EXPLORER_H