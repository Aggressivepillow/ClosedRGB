#include <iostream>
#include <string>
#include <sstream>
#include "DeviceManager.h"
#include "Color.h"
#include "Logger.h"
#include "Platform.h"
#include "controllers/RyujinLCDController.h"
#include "Effect.h"

void PrintHelp() {
    std::cout << "\nCommands:\n";
    std::cout << "  list                              - List detected devices\n";
    std::cout << "  color <r> <g> <b>                 - Set all devices to RGB\n";
    std::cout << "  color <idx> <r> <g> <b>           - Set one device by index\n";
    std::cout << "  hex <#RRGGBB>                     - Set all devices from hex\n";
    std::cout << "  hex <idx> <#RRGGBB>               - Set one device from hex\n";
    std::cout << "  effect <name>                     - Set effect on all devices\n";
    std::cout << "  effect <idx> <name>               - Set effect on one device\n";
    std::cout << "  profile save <name>               - Save current state as profile\n";
    std::cout << "  profile load <name>               - Load and apply a profile\n";
    std::cout << "  screen                            - Update Ryujin LCD with current stats\n";
    std::cout << "  save                              - Save current colors as defaults\n";
    std::cout << "  load                              - Load and apply saved defaults\n";
    std::cout << "  detect                            - Rescan devices\n";
    std::cout << "  help                              - Show this help\n";
    std::cout << "  quit / exit                       - Exit\n\n";
}

int main() {
    Platform::Initialize();

    LOG_INFO("ClosedRGB starting...");

    DeviceManager manager;
    manager.DetectDevices();

    if (manager.LoadDefaults()) {
        manager.ApplyDefaults();
    }

    manager.ListDevices();
    PrintHelp();

    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) break;

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "quit" || cmd == "exit") break;
        else if (cmd == "help") PrintHelp();
        else if (cmd == "list") manager.ListDevices();
        else if (cmd == "detect") {
            manager.DetectDevices();
            manager.ListDevices();
        }
        else if (cmd == "save") {
            if (manager.SaveDefaults()) {
                LOG_INFO("Defaults saved");
            }
        }
        else if (cmd == "load") {
            if (manager.LoadDefaults()) {
                manager.ApplyDefaults();
                LOG_INFO("Defaults loaded and applied");
            }
        }
        else if (cmd == "screen") {
            const auto& devices = manager.GetDevices();
            for (const auto& d : devices) {
                if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                    lcd->UpdateScreen();
                    LOG_INFO("Ryujin screen updated");
                }
            }
        }
        else if (cmd == "effect") {
            std::string arg1, arg2;
            iss >> arg1;
            if (iss >> arg2) {
                // effect <idx> <name>
                int idx = std::stoi(arg1);
                auto effects = EffectManager::GetBuiltInEffects();
                bool found = false;
                for (const auto& e : effects) {
                    if (e.name == arg2) {
                        manager.SetEffect(idx, e);
                        found = true;
                        break;
                    }
                }
                if (!found) LOG_WARN("Unknown effect");
            } else {
                // effect <name>
                auto effects = EffectManager::GetBuiltInEffects();
                bool found = false;
                for (const auto& e : effects) {
                    if (e.name == arg1) {
                        manager.SetAllEffect(e);
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    LOG_WARN("Unknown effect. Available: Static, Breathing, Color Cycle, Off");
                }
            }
        }
        else if (cmd == "profile") {
            std::string sub, name;
            iss >> sub >> name;
            if (sub == "save") {
                manager.SaveProfile(name + ".profile", name);
            } else if (sub == "load") {
                manager.LoadAndApplyProfile(name + ".profile");
            } else {
                LOG_WARN("Usage: profile save <name>  or  profile load <name>");
            }
        }
        else if (cmd == "color") {
            int a, b, c, d;
            if (iss >> a >> b >> c >> d) {
                const auto& devices = manager.GetDevices();
                if (a >= 0 && a < static_cast<int>(devices.size())) {
                    devices[a]->SetColor(
                        static_cast<uint8_t>(b),
                        static_cast<uint8_t>(c),
                        static_cast<uint8_t>(d));
                    LOG_INFO("Color set on device " << a);
                } else {
                    LOG_WARN("Invalid device index");
                }
            } else {
                iss.clear();
                iss.str(line);
                iss >> cmd >> a >> b >> c;
                if (iss) {
                    manager.SetAllColor(
                        static_cast<uint8_t>(a),
                        static_cast<uint8_t>(b),
                        static_cast<uint8_t>(c));
                    LOG_INFO("Color set on all devices");
                } else {
                    LOG_WARN("Usage: color <r> <g> <b>  or  color <idx> <r> <g> <b>");
                }
            }
        }
        else if (cmd == "hex") {
            std::string arg1, arg2;
            iss >> arg1;
            if (iss >> arg2) {
                int idx = std::stoi(arg1);
                const auto& devices = manager.GetDevices();
                if (idx >= 0 && idx < static_cast<int>(devices.size())) {
                    Color col = Color::FromHex(arg2);
                    devices[idx]->SetColor(col.r, col.g, col.b);
                    LOG_INFO("Color set on device " << idx);
                } else {
                    LOG_WARN("Invalid device index");
                }
            } else {
                Color col = Color::FromHex(arg1);
                manager.SetAllColor(col.r, col.g, col.b);
                LOG_INFO("Color set on all devices to " << col.ToHex());
            }
        }
        else if (!cmd.empty()) {
            LOG_WARN("Unknown command. Type 'help'.");
        }
    }

    LOG_INFO("Exiting.");
    return 0;
}
