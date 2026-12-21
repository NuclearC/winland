#ifndef WINLAND_UTIL_RESOURCES_H_
#define WINLAND_UTIL_RESOURCES_H_

#include <string>

// Finds our files wherever we were started from.
namespace NC::Winland::Util {

// The full path of one, given as "./resources/icons/PROGM001.PNG". The
// resources folder is looked for next to the executable, in the two folders
// above it (for running from the build folder), and then in the current one.
// Absolute paths, and empty ones, stay as they are.
std::string GetResourcePath(const std::string &path);

// A command for /bin/sh that starts another of our programs, which is next to
// this one or, in the build folder, in one of its own there. Just the name, for
// PATH, if it is in neither.
std::string GetProgramCommand(const std::string &name);

} // namespace NC::Winland::Util

#endif
