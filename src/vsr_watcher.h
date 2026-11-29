#pragma once
#include "common.h"
#include <thread>
namespace tiny {
inline constexpr UINT changedMessage = WM_APP + 2;
class Watcher {
    Handle stop_;
    std::thread thread_;

  public:
    explicit Watcher(HWND);
    ~Watcher();
    Watcher(const Watcher&) = delete;
};
} // namespace tiny
