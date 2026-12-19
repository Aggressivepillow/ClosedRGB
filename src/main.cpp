#include <iostream>
#include <string>
#include <sstream>
#include "DeviceManager.h"
#include "Color.h"
#include "Logger.h"
#include "Platform.h"

void PrintHelp() {
    std::cout << "\nCommands:\n";
    std::cout << "  list                  - List detected devices\n";
    std::cout << "  color <r> <g> <b>     - Set all devices to RGB color (0-255)\n";
    std::cout << "  hex <#RRGGBB>         - Set all devices from hex color\n";
    std::cout << "  detect                - Run device detection\n";
    std::cout << "  help                  - Show this help\n";
    std::cout << "  quit / exit           - Exit\n\n";
}

int main() {
    Platform::Initialize();

    LOG_INFO("ClosedRGB starting...");

    DeviceManager manager;
    manager.DetectDevices();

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
        else if (cmd == "color") {
            int r, g, b;
            if (iss >> r >> g >> b) {
                manager.SetAllColor(
                    static_cast<uint8_t>(r),
                    static_cast<uint8_t>(g),
                    static_cast<uint8_t>(b));
                LOG_INFO("Color set");
            } else {
                LOG_WARN("Usage: color <r> <g> <b>");
            }
        }
        else if (cmd == "hex") {
            std::string hex;
            if (iss >> hex) {
                Color c = Color::FromHex(hex);
                manager.SetAllColor(c.r, c.g, c.b);
                LOG_INFO("Color set to " << c.ToHex());
            } else {
                LOG_WARN("Usage: hex <#RRGGBB>");
            }
        }
        else if (!cmd.empty()) {
            LOG_WARN("Unknown command. Type 'help'.");
        }
    }

    LOG_INFO("Exiting.");
    return 0;
}
