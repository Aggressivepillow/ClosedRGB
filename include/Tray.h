#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// The ClosedRGB icon in the Windows notification area, shown by the background
// (startup) copy. Left click or "Open ClosedRGB" brings up the GUI;
// "Reconnect devices" and "Exit" are picked up by the background's main loop.
// Does nothing on other systems (Start() returns false).
class TrayIcon {
public:
    TrayIcon();
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool Start();

    // True once per "Reconnect devices" click.
    bool TakeReconnect() { return reconnect_.exchange(false); }
    // True once after the PC wakes from sleep.
    bool TakeResumed() { return resumed_.exchange(false); }
    bool ExitRequested() const { return exit_.load(); }

    // What the tooltip, the menu and the icon's badge report. "Starting" until
    // the first call.
    void SetStatus(bool haveLighting, const std::vector<std::string>& missing);

    // Small notification from the icon.
    void Notify(const std::string& title, const std::string& text);

    // Bring an open GUI window to the front. False if there is none.
    static bool ShowGuiWindow();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::atomic<bool> reconnect_{false};
    std::atomic<bool> resumed_{false};
    std::atomic<bool> exit_{false};
    std::mutex statusMutex_;
    std::string status_ = "Starting...";
    bool attention_ = false;
};
