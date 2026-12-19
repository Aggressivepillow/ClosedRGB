#pragma once

class TrayManager {
public:
    static void Init();
    static void MinimizeToTray();
    static void RestoreFromTray();
    static bool IsMinimized();

private:
    static bool minimized_;
};
