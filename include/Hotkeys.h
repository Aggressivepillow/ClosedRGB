#pragma once

#include <string>
#include <functional>
#include <map>

class HotkeyManager {
public:
    static void Register(const std::string& key, std::function<void()> action);
    static void Process(const std::string& key);
    static void Clear();

private:
    static std::map<std::string, std::function<void()>> bindings_;
};
