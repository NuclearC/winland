
#include "event.h"

#include "backend/input/device.h"
#include "backend/output/output.h"
#include "backend/shell/toplevel.h"

namespace NC::Winland::Backend::Event {

Args::Args() = default;
Args::~Args() = default;

Observable::Observable(std::size_t num_events) : event_callbacks_(num_events) {}

}; // namespace NC::Winland::Backend::Event
