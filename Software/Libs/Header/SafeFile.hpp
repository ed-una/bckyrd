/**
 ******************************************************************************
 * @file    SafeFile.hpp
 * @brief   Saving a file so that a power loss never leaves it half written.
 ******************************************************************************
 *
 * The watch's file system has no atomic replace, and rewriting a file in
 * place loses it if the power goes mid-write: a half-written progress.json
 * reads as first launch. So a file is saved in three steps:
 *
 *  1. the new contents go to "<path>.tmp" (begin(), the caller's writes);
 *  2. the old file is removed;
 *  3. the .tmp is renamed into its place (commit() does 2 and 3).
 *
 * A power loss during step 1 leaves the old file whole, and the unfinished
 * .tmp is simply written over next time. One between steps 2 and 3 leaves no
 * file but the new one, whole, under its .tmp name: recover(), which every
 * reader calls first, puts it in place.
 ******************************************************************************
 */

#ifndef SAFE_FILE_HPP
#define SAFE_FILE_HPP

#include <cstddef>
#include <memory>

#include "SDK/Interfaces/IFileSystem.hpp"

namespace SafeFile
{

constexpr std::size_t kPathSize = SDK::Interface::IFileSystem::skMaxPathLen;

/// "<path>.tmp" into @p out. False if it does not fit.
bool tmpPath(const char* path, char (&out)[kPathSize]);

/// Step 1: "<path>.tmp", opened empty for writing; nullptr if it can't be.
std::unique_ptr<SDK::Interface::IFile> begin(SDK::Interface::IFileSystem& fs, const char* path);

/// Steps 2 and 3: flush and close @p file (from begin()) and, if that works
/// and @p ok (the caller's writes all went through), put it in place of
/// @p path. On any failure the .tmp is removed and @p path is left as it was
/// (or, if only the rename failed, recover() finishes the job next time).
bool commit(SDK::Interface::IFileSystem& fs, std::unique_ptr<SDK::Interface::IFile> file, const char* path,
            bool ok);

/// Before reading @p path: if a power loss fell between commit()'s remove and
/// rename, the new contents are still under the .tmp name; put them in place.
void recover(SDK::Interface::IFileSystem& fs, const char* path);

/// Remove @p path and any .tmp left beside it.
void remove(SDK::Interface::IFileSystem& fs, const char* path);

} // namespace SafeFile

#endif // SAFE_FILE_HPP
