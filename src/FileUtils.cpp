#include "FileUtils.h"

#include <filesystem>
#include <fstream>
#include <iterator>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

bool readAllBytes(const std::string& path, std::vector<unsigned char>& out) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return false;
    }

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }

    out.assign(std::istreambuf_iterator<char>(in),
               std::istreambuf_iterator<char>());
    return true;
}

bool replaceFile(const std::string& tempPath, const std::string& finalPath) {
    std::error_code ignored;

#ifdef _WIN32
    const std::wstring src = std::filesystem::path(tempPath).wstring();
    const std::wstring dst = std::filesystem::path(finalPath).wstring();
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (MoveFileExW(src.c_str(), dst.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
        const DWORD err = GetLastError();
        if (err != ERROR_SHARING_VIOLATION && err != ERROR_ACCESS_DENIED) {
            break;
        }
        Sleep(10);
    }
    std::filesystem::remove(tempPath, ignored);
    return false;
#else
    std::filesystem::rename(tempPath, finalPath, ignored);
    if (ignored) {
        std::filesystem::remove(tempPath, ignored);
        return false;
    }
    return true;
#endif
}
