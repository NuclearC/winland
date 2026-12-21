
#ifndef WINLAND_BACKEND_INPUT_CURSOR_H_
#define WINLAND_BACKEND_INPUT_CURSOR_H_

#include "device.h"

struct WlrPointer;
struct WlrPointerMotionArgs;
struct WlrPointerButtonArgs;
struct WlrPointerScrollArgs;

namespace NC::Winland::Backend::Input {

enum class CursorEventType : size_t {
  kMotion = static_cast<size_t>(DeviceEventType::NUM_EVENTS), // args.motion
  kButton,                                                    // args.button
  kScroll,                                                    // args.scroll

  NUM_EVENTS
};

class Cursor : public Device {
private:
  WlrPointer *handle_; // null once the device is gone

  static int OnMotion(void *user_data, const ::WlrPointerMotionArgs *args);
  static int OnButton(void *user_data, const ::WlrPointerButtonArgs *args);
  static int OnScroll(void *user_data, const ::WlrPointerScrollArgs *args);
  static void OnDestroy(void *user_data);

public:
  explicit Cursor(WlrPointer *handle);
  ~Cursor() override;

  DeviceType GetType() const override;
  bool IsConnected() const override;
};

} // namespace NC::Winland::Backend::Input

#endif
