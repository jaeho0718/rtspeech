#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <filesystem>
#include <vector>
#include <string>

namespace rtspeech {

/**
 * @brief 파일 시스템 유틸리티 클래스
 */
class FileSystem {
public:
    /**
     * @brief 파일/디렉터리 존재 확인
     */
    static bool exists(const std::filesystem::path& path);

    /**
     * @brief 디렉터리 여부 확인
     */
    static bool isDirectory(const std::filesystem::path& path);

    /**
     * @brief 파일 여부 확인
     */
    static bool isFile(const std::filesystem::path& path);

    /**
     * @brief 파일 크기 가져오기
     */
    static size_t getFileSize(const std::filesystem::path& path);

    /**
     * @brief 디렉터리 목록 가져오기
     */
    static std::vector<std::filesystem::path> listDirectory(
        const std::filesystem::path& path,
        bool includeHidden = false
    );

    /**
     * @brief 확장자 추출 (소문자, 점 제외)
     */
    static std::string getExtension(const std::filesystem::path& path);

    /**
     * @brief 파일 크기를 읽기 쉬운 형식으로 변환
     */
    static std::string formatFileSize(size_t bytes);
};

} // namespace rtspeech

#endif // FILESYSTEM_H