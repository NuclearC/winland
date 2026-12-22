#include "small_icons.h"

#include "draw/png_image.h"
#include "util/resources.h"

#include <string>

namespace NC::Winland::Draw::Controls::SmallIcons {
namespace {

// From resources/icons/small. Null if it can't be read.
std::shared_ptr<const Buffer> Load(const std::string &name) {
  return LoadPng(
      Util::GetResourcePath("./resources/icons/small/" + name + ".PNG"));
}

} // namespace

std::shared_ptr<const Buffer> Folder() {
  static const auto icon = Load("FOLDER");
  return icon;
}

std::shared_ptr<const Buffer> Document() {
  static const auto icon = Load("DOCUMENT");
  return icon;
}

std::shared_ptr<const Buffer> Program() {
  static const auto icon = Load("PROGRAM");
  return icon;
}

} // namespace NC::Winland::Draw::Controls::SmallIcons
