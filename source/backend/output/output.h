
#ifndef WINLAND_BACKEND_OUTPUT_OUTPUT_H_
#define WINLAND_BACKEND_OUTPUT_OUTPUT_H_

#include "backend/event/event.h"

#include <string>

struct WlrOutput;
struct WlrOutputFrameArgs;

namespace NC::Winland::Backend::Output {

enum class OutputEventType : size_t {
  kDestroy = 0,
  kFrame, // args.frame; draw into args.frame.pixels, return false to skip
          // rendering this frame

  NUM_EVENTS
};

class Output : public Event::Observable {
private:
  WlrOutput *handle_; // null once the output is gone
  std::string name_;

  static int OnFrame(void *user_data, ::WlrOutputFrameArgs *args);
  static void OnDestroy(void *user_data);

public:
  explicit Output(WlrOutput *handle);
  Output(const Output &) = delete; // the C side holds a pointer to us
  Output &operator=(const Output &) = delete;
  ~Output();

  bool IsConnected() const;
  const std::string &GetName() const;

  // 0 once disconnected.
  int GetWidth() const;
  int GetHeight() const;
  int GetRefresh() const; // mHz
};

} // namespace NC::Winland::Backend::Output

#endif
