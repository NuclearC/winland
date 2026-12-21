
#ifndef WINLAND_BACKEND_INPUT_DEVICE_H_
#define WINLAND_BACKEND_INPUT_DEVICE_H_

#include "backend/event/event.h"

#include <string>

namespace NC::Winland::Backend::Input {

enum class DeviceType {
  kUnknown,
  kCursor,
  kKeyboard,
};

enum class DeviceEventType : size_t { kDestroy, NUM_EVENTS };

class Device : public Event::Observable {
private:
  std::string name_;

public:
  explicit Device(std::string name,
                  std::size_t num_events =
                      static_cast<size_t>(DeviceEventType::NUM_EVENTS));
  Device(const Device &) = delete; // the C side holds a pointer to us
  Device &operator=(const Device &) = delete;
  virtual ~Device() = default;

  virtual DeviceType GetType() const = 0;

  // False once the device was unplugged (after kDestroy).
  virtual bool IsConnected() const = 0;

  const std::string &GetName() const;
};

} // namespace NC::Winland::Backend::Input

#endif
