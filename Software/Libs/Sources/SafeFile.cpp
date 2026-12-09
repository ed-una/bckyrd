/**
 ******************************************************************************
 * @file    SafeFile.cpp
 * @brief   Saving a file so that a power loss never leaves it half written
 *          (see SafeFile.hpp).
 ******************************************************************************
 */

#include "SafeFile.hpp"

#include <cstdio>

#define LOG_MODULE_PRX      "SafeFile"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace SafeFile
{

bool tmpPath(const char* path, char (&out)[kPathSize])
{
    if (path == nullptr) {
        return false;
    }
    const int n = std::snprintf(out, sizeof(out), "%s.tmp", path);
    return n > 0 && static_cast<std::size_t>(n) < sizeof(out);
}

std::unique_ptr<SDK::Interface::IFile> begin(SDK::Interface::IFileSystem& fs, const char* path)
{
    char tmp[kPathSize];
    if (!tmpPath(path, tmp)) {
        return nullptr;
    }
    std::unique_ptr<SDK::Interface::IFile> file = fs.file(tmp);
    if (!file || !file->open(true, true)) {
        return nullptr;
    }
    return file;
}

bool commit(SDK::Interface::IFileSystem& fs, std::unique_ptr<SDK::Interface::IFile> file, const char* path,
            bool ok)
{
    char tmp[kPathSize];
    if (!file || !tmpPath(path, tmp)) {
        return false;
    }
    ok = file->flush() && ok;
    ok = file->close() && ok;
    file.reset();
    if (!ok) {
        LOG_ERROR("Could not write %s; the old copy is kept\n", path);
        fs.remove(tmp);
        return false;
    }
    if (fs.exist(path) && !fs.remove(path)) {
        LOG_ERROR("Could not replace %s; the old copy is kept\n", path);
        fs.remove(tmp);
        return false;
    }
    if (!fs.rename(tmp, path)) {
        LOG_ERROR("Could not rename %s into place; it is kept for next time\n", tmp);
        return false;
    }
    return true;
}

void recover(SDK::Interface::IFileSystem& fs, const char* path)
{
    char tmp[kPathSize];
    if (tmpPath(path, tmp) && !fs.exist(path) && fs.exist(tmp)) {
        LOG_WARNING("Finishing a save of %s cut short last time\n", path);
        fs.rename(tmp, path);
    }
}

void remove(SDK::Interface::IFileSystem& fs, const char* path)
{
    char tmp[kPathSize];
    if (fs.exist(path)) {
        fs.remove(path);
    }
    if (tmpPath(path, tmp) && fs.exist(tmp)) {
        fs.remove(tmp);
    }
}

} // namespace SafeFile
