#include "app/about_dialog.h"

#include "draw/theme.h"

#include <sys/utsname.h>

#include <cstdint>
#include <format>
#include <fstream>
#include <functional>
#include <limits>
#include <string>
#include <utility>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;

namespace {

constexpr int kIconSize = 32;
constexpr int kSpace = 12; // around the icon, and between the parts
constexpr int kTextWidth = 260;

// E.g. "Linux 6.12.1 (x86_64)".
std::string DescribeSystem() {
  utsname name;
  if (uname(&name) != 0) {
    return "Unknown system";
  }
  return std::format("{} {} ({})", name.sysname, name.release, name.machine);
}

// What programs can still get, which is more than what is unused.
std::string DescribeMemory() {
  std::ifstream info("/proc/meminfo");
  std::string key;
  std::uint64_t kilobytes = 0;
  while (info >> key >> kilobytes) {
    if (key == "MemAvailable:") {
      return std::format("Memory: {} MB free", kilobytes / 1024);
    }
    info.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
  }
  return "Memory: unknown";
}

} // namespace

AboutDialog::AboutDialog(const std::string &program, std::string description,
                         std::shared_ptr<const Draw::Buffer> icon,
                         std::shared_ptr<Draw::Text::Font> font)
    : Dialog("About " + program, std::move(font)), icon_(std::move(icon)),
      name_(program), description_(std::move(description)) {
  Layout();
  line_.SetBackground(&Draw::Theme::line);
  ok_.SetText("OK");
  ok_.SetOnClick(std::bind_front(&AboutDialog::Close, this));
  SetDefaultButton(ok_);
}

void AboutDialog::Layout() {
  const int row = GetLineHeight() + 2;
  const int text_x = kSpace + kIconSize + kSpace;
  const int width = text_x + kTextWidth + kSpace;

  int y = kSpace;
  const auto add_text = [&](Controls::Label &label) {
    Add(label, Controls::MakeRect(text_x, y, kTextWidth, row));
    y += row;
  };
  Add(icon_, Controls::MakeRect(kSpace, kSpace, kIconSize, kIconSize));
  add_text(name_);
  add_text(description_);
  y += kGap;
  Add(line_, Controls::MakeRect(text_x, y, kTextWidth, 1));
  y += 1 + kGap;
  add_text(system_);
  add_text(memory_);
  y += kSpace;
  Add(ok_, Controls::MakeRect((width - kButtonWidth) / 2, y, kButtonWidth,
                              kButtonHeight));
  SetClientSize(Controls::MakeSize(width, y + kButtonHeight + kSpace));
}

void AboutDialog::OnOpened() {
  system_.SetText(DescribeSystem());
  memory_.SetText(DescribeMemory());
  Dialog::OnOpened(); // focuses OK
}

} // namespace NC::Winland::App
