#ifndef PROGMAN_PROGRAMS_H_
#define PROGMAN_PROGRAMS_H_

#include <string>
#include <vector>

namespace Progman {

// Something that can be started from a program group.
struct Program {
  std::string name;
  std::string command; // for /bin/sh -c
  std::string icon;    // for GetIcon
};

// Programs shown together in one window.
struct ProgramList {
  std::string title;
  std::vector<Program> programs; // sorted by name
};

// The applications installed on the system, from their .desktop files
// (freedesktop.org Desktop Entry Specification), sorted into groups by
// category. "Main" comes first and is always there; other groups only if
// something is in them.
std::vector<ProgramList> LoadInstalledPrograms();

// Starts the program and returns at once. It keeps running when we exit.
void Launch(const Program &program);

} // namespace Progman

#endif
