#ifndef WINLAND_UTIL_SPAWN_H_
#define WINLAND_UTIL_SPAWN_H_

#include <string>

namespace NC::Winland::Util {

// Starts `command` with /bin/sh and returns at once, without waiting for it.
// Its output goes where ours does (see winland --log).
void Spawn(const std::string &command);

} // namespace NC::Winland::Util

#endif
