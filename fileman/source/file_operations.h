#ifndef FILEMAN_FILE_OPERATIONS_H_
#define FILEMAN_FILE_OPERATIONS_H_

#include <expected>
#include <filesystem>
#include <string>

// What can be done to files and folders. None of these ever replaces a file
// that exists. They know nothing of the rest of the program, so they can run on
// another thread.
namespace Fileman {

// Where the file is now, or else what went wrong.
using Result = std::expected<std::filesystem::path, std::string>;

// `name` must be one for a file: see IsFileName.
Result MakeFolder(const std::filesystem::path &parent, const std::string &name);
Result Rename(const std::filesystem::path &path, const std::string &name);
// Not empty, "." or "..", and without a slash.
bool IsFileName(const std::string &name);

// Puts a copy in the folder, with everything in it. If the name is taken, the
// copy gets another, as "report (2).txt".
Result CopyInto(const std::filesystem::path &path,
                const std::filesystem::path &folder);
// Moves it there. Fails if the name is taken.
Result MoveInto(const std::filesystem::path &path,
                const std::filesystem::path &folder);

// The user's trash, where Trash puts files (freedesktop.org Trash
// specification). May not exist yet.
std::filesystem::path GetTrashFolder();
// Moves it to the trash. Fails if that is on another disk.
Result Trash(const std::filesystem::path &path);
// Deletes it for good, with everything in it. Links are deleted, not followed.
Result Delete(const std::filesystem::path &path);

// Whether the path is the folder, or somewhere in it.
bool IsInside(const std::filesystem::path &path,
              const std::filesystem::path &folder);

} // namespace Fileman

#endif
