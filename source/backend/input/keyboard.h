
#ifndef WINLAND_BACKEND_INPUT_KEYBOARD_H_
#define WINLAND_BACKEND_INPUT_KEYBOARD_H_

#include "device.h"

struct WlrKeyboard;
struct WlrKeyboardKeyArgs;

namespace NC::Winland::Backend::Input {

enum class KeyboardEventType : size_t {
  kKey = static_cast<size_t>(DeviceEventType::NUM_EVENTS), // args.key

  NUM_EVENTS
};

class Keyboard : public Device {
private:
  WlrKeyboard *handle_; // null once the device is gone

  static int OnKey(void *user_data, const ::WlrKeyboardKeyArgs *args);
  static void OnDestroy(void *user_data);

public:
  explicit Keyboard(WlrKeyboard *handle);
  ~Keyboard() override;

  DeviceType GetType() const override;
  bool IsConnected() const override;
};

} // namespace NC::Winland::Backend::Input

#endif
