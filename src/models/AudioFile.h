#ifndef AUDIO_FILE_H
#define AUDIO_FILE_H

#include <filesystem>
#include <string>
#include <chrono>

namespace rtspeech {

/**
 * @brief 오디오 파일 정보 클래스
 */
class AudioFile {
private:
    std::filesystem::path filePath;
    std::string fileName;
    size_t fileSize;
    std::chrono::seconds duration;
    std::string format;

public:
    /**
     * @brief 생성자
     * @param path 파일 경로
     */
    explicit AudioFile(const std::filesystem::path& path);

    /**
     * @brief 파일 유효성 검사
     * @return true if valid
     */
    bool isValid() const;

    /**
     * @brief 포맷된 정보 문자열
     * @return 파일 정보 문자열
     */
    std::string getFormattedInfo() const;

    /**
     * @brief 재생 시간 설정
     */
    void setDuration(std::chrono::seconds dur);

    // Getters
    std::filesystem::path getPath() const;
    std::string getFileName() const;
    size_t getFileSize() const;
    std::string getFormat() const;
    std::chrono::seconds getDuration() const;
};

} // namespace rtspeech

#endif // AUDIO_FILE_H