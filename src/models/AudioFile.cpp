#include "AudioFile.h"
#include "../utils/FileSystem.h"
#include <sstream>
#include <iomanip>

namespace rtspeech {

AudioFile::AudioFile(const std::filesystem::path& path)
    : filePath(path),
      fileName(path.filename().string()),
      fileSize(0),
      duration(0) {

    if (std::filesystem::exists(path)) {
        fileSize = FileSystem::getFileSize(path);
        format = FileSystem::getExtension(path);
    }
}

bool AudioFile::isValid() const {
    return std::filesystem::exists(filePath) &&
           std::filesystem::is_regular_file(filePath) &&
           !format.empty();
}

std::string AudioFile::getFormattedInfo() const {
    std::stringstream ss;

    ss << "File: " << fileName << "\n";
    ss << "Path: " << filePath.string() << "\n";
    ss << "Size: " << FileSystem::formatFileSize(fileSize) << "\n";
    ss << "Format: " << format << "\n";

    if (duration.count() > 0) {
        int mins = duration.count() / 60;
        int secs = duration.count() % 60;
        ss << "Duration: " << std::setfill('0') << std::setw(2) << mins
           << ":" << std::setw(2) << secs;
    }

    return ss.str();
}

void AudioFile::setDuration(std::chrono::seconds dur) {
    duration = dur;
}

std::filesystem::path AudioFile::getPath() const {
    return filePath;
}

std::string AudioFile::getFileName() const {
    return fileName;
}

size_t AudioFile::getFileSize() const {
    return fileSize;
}

std::string AudioFile::getFormat() const {
    return format;
}

std::chrono::seconds AudioFile::getDuration() const {
    return duration;
}

} // namespace rtspeech