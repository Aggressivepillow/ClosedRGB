#pragma once

struct ImVec4;

enum class Theme {
    Dark,
    Light
};

// ClosedRGB's look (owner: "dark grey and lilac"): neutral dark greys with
// lilac accents. A light variant is offered in Settings.
class ThemeManager {
public:
    static Theme GetCurrent();
    static void SetTheme(Theme theme);  // colours only; keeps sizes

    // Colours for the current theme.
    static void ApplyToImGui();
    // Rounding, padding and spacing at 100% (call ScaleAllSizes after).
    static void ApplyShape();

    // Accent colours for widgets drawn by hand.
    static ImVec4 Accent();      // lilac
    static ImVec4 AccentSoft();  // light lilac
    static ImVec4 Good();        // green (status OK)
    static ImVec4 Warn();
    static ImVec4 Bad();
    static ImVec4 Muted();       // secondary text
    static ImVec4 ClearColor();  // window background behind ImGui

private:
    static Theme current_;
};
