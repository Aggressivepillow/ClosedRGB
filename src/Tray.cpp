#include "Tray.h"
#include "Logger.h"

bool TrayManager::minimized_ = false;

void TrayManager::Init() {
    LOG_INFO("Tray manager initialized (stub)");
}

void TrayManager::MinimizeToTray() {
    minimized_ = true;
    LOG_INFO("Minimized to tray");
}

void TrayManager::RestoreFromTray() {
    minimized_ = false;
    LOG_INFO("Restored from tray");
}

bool TrayManager::IsMinimized() {
    return minimized_;
}
