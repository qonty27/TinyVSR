#include "vsr_watcher.h"
#include "vsr_registry.h"
namespace tiny {
Watcher::Watcher(HWND hwnd) : stop_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
    if (!stop_)
        throw std::runtime_error("Watcher stop event failed");
    thread_ = std::thread([this, hwnd] {
        Handle event(CreateEventW(nullptr, FALSE, FALSE, nullptr));
        while (WaitForSingleObject(stop_.get(), 0) == WAIT_TIMEOUT) {
            Key key;
            try {
                auto s = readState();
                key = openKey(HKEY_LOCAL_MACHINE, s.path.c_str(), KEY_NOTIFY);
            } catch (...) {
            }
            if (!event || !key ||
                RegNotifyChangeKeyValue(key.get(), FALSE, REG_NOTIFY_CHANGE_LAST_SET, event.get(), TRUE) !=
                    ERROR_SUCCESS) {
                if (WaitForSingleObject(stop_.get(), 30000) != WAIT_TIMEOUT)
                    break;
            } else {
                HANDLE handles[] = {stop_.get(), event.get()};
                auto result = WaitForMultipleObjects(2, handles, FALSE, 30000);
                if (result == WAIT_OBJECT_0)
                    break;
                key.reset();
                ResetEvent(event.get());
            }
            PostMessageW(hwnd, changedMessage, 0, 0);
        }
    });
}
Watcher::~Watcher() {
    SetEvent(stop_.get());
    if (thread_.joinable())
        thread_.join();
}
} // namespace tiny
