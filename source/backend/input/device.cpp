
#include "device.h"

namespace NC::Winland::Backend::Input {

Device::Device(std::string name, std::size_t num_events)
    : Event::Observable(num_events), name_(std::move(name)) {}

const std::string &Device::GetName() const { return name_; }

} // namespace NC::Winland::Backend::Input
