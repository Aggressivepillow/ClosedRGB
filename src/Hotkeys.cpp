#include "Hotkeys.h"
#include "Logger.h"

std::map<std::string, std::function<void()>> HotkeyManager::bindings_;

void HotkeyManager::Register(const std::string& key, std::function<void()> action) {
    bindings_[key] = action;
    LOG_INFO("Registered hotkey: " << key);
}

void HotkeyManager::Process(const std::string& key) {
    auto it = bindings_.find(key);
    if (it != bindings_.end()) {
        it->second();
    }
}

void HotkeyManager::Clear() {
    bindings_.clear();
}
