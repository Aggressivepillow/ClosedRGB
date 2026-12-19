#pragma once

enum class Theme {
    Dark,
    Light
};

class ThemeManager {
public:
    static Theme GetCurrent();
    static void SetTheme(Theme theme);
    static void ApplyToImGui();

private:
    static Theme current_;
};
