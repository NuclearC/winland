#ifndef WINLAND_APP_LAUNCH_H_
#define WINLAND_APP_LAUNCH_H_

#include <string>
#include <vector>

namespace NC::Winland::App {

// Starts a program, found in PATH, and returns at once. It keeps running when
// we exit. `args` starts with its name; no shell looks at them. It starts in
// `directory`, or in ours if that is empty or can't be entered. False if it
// couldn't be started, e.g. as there is no such program.
bool Launch(const std::vector<std::string> &args,
            const std::string &directory = {});

} // namespace NC::Winland::App

#endif
