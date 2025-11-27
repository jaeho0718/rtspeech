#include "FileSystem.h"
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>

namespace rtspeech {

bool FileSystem::exists(const std::filesystem::path& path) {
    return std::filesystem::exists(path);
}

bool FileSystem::isDirectory(const std::filesystem::path& path) {
    return std::filesystem::is_directory(path);
}

bool FileSystem::isFile(const std::filesystem::path& path) {
    return std::filesystem::is_regular_file(path);
}

size_t FileSystem::getFileSize(const std::filesystem::path& path) {
    try {
        return std::filesystem::file_size(path);
    } catch (const std::filesystem::filesystem_error&) {
        return 0;
    }
}

std::vector<std::filesystem::path> FileSystem::listDirectory(
    const std::filesystem::path& path,
    bool includeHidden
) {
    std::vector<std::filesystem::path> result;

    if (!std::filesystem::is_directory(path)) {
        return result;
    }

    try {
        for (const auto& entry : std::filesystem::directory_iterator(path)) {
            std::string filename = entry.path().filename().string();

            if (!includeHidden && !filename.empty() && filename[0] == '.') {
                continue;
            }

            result.push_back(entry.path());
        }
    } catch (const std::filesystem::filesystem_error&) {
        // 권한 없음 등의 에러 무시
    }

    return result;
}

std::string FileSystem::getExtension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    if (!ext.empty() && ext[0] == '.') {
        ext = ext.substr(1);
    }
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    return ext;
}

std::string FileSystem::formatFileSize(size_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unitIndex = 0;
    auto size = static_cast<double>(bytes);

    while (size >= 1024.0 && unitIndex < 4) {
        size /= 1024.0;
        unitIndex++;
    }

    char buffer[64];
    if (unitIndex == 0) {
        snprintf(buffer, sizeof(buffer), "%zu %s", bytes, units[unitIndex]);
    } else {
        snprintf(buffer, sizeof(buffer), "%.2f %s", size, units[unitIndex]);
    }

    return std::string(buffer);
}

} // namespace rtspeech