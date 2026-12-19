#include "Theme.h"
#include "imgui.h"

Theme ThemeManager::current_ = Theme::Dark;

Theme ThemeManager::GetCurrent() {
    return current_;
}

void ThemeManager::SetTheme(Theme theme) {
    current_ = theme;
    ApplyToImGui();
}

void ThemeManager::ApplyToImGui() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    if (current_ == Theme::Dark) {
        colors[ImGuiCol_WindowBg] = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);
        colors[ImGuiCol_ChildBg] = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
        colors[ImGuiCol_Text] = ImVec4(0.92f, 0.92f, 0.94f, 1.00f);
        colors[ImGuiCol_Button] = ImVec4(0.72f, 0.55f, 0.85f, 1.00f);
        colors[ImGuiCol_ButtonHovered] = ImVec4(0.80f, 0.65f, 0.92f, 1.00f);
        colors[ImGuiCol_ButtonActive] = ImVec4(0.65f, 0.48f, 0.78f, 1.00f);
    } else {
        colors[ImGuiCol_WindowBg] = ImVec4(0.94f, 0.94f, 0.96f, 1.00f);
        colors[ImGuiCol_ChildBg] = ImVec4(0.90f, 0.90f, 0.92f, 1.00f);
        colors[ImGuiCol_Text] = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);
        colors[ImGuiCol_Button] = ImVec4(0.55f, 0.40f, 0.70f, 1.00f);
        colors[ImGuiCol_ButtonHovered] = ImVec4(0.65f, 0.50f, 0.80f, 1.00f);
        colors[ImGuiCol_ButtonActive] = ImVec4(0.45f, 0.32f, 0.60f, 1.00f);
    }
}
