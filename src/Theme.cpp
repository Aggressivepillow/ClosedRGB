#include "Theme.h"
#include "imgui.h"

Theme ThemeManager::current_ = Theme::Dark;

namespace {
ImVec4 Hex(unsigned rgb, float a = 1.0f) {
    return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f,
                  (rgb & 0xFF) / 255.0f, a);
}
}  // namespace

Theme ThemeManager::GetCurrent() {
    return current_;
}

void ThemeManager::SetTheme(Theme theme) {
    current_ = theme;
    ApplyToImGui();
}

ImVec4 ThemeManager::Accent() { return current_ == Theme::Dark ? Hex(0xC3A6F0) : Hex(0x7E5BB8); }
ImVec4 ThemeManager::AccentSoft() { return current_ == Theme::Dark ? Hex(0xE2D4FA) : Hex(0x9A7BD0); }
ImVec4 ThemeManager::Good() { return current_ == Theme::Dark ? Hex(0x7FD9A8) : Hex(0x1F9A5C); }
ImVec4 ThemeManager::Warn() { return current_ == Theme::Dark ? Hex(0xF2C14E) : Hex(0xB7830F); }
ImVec4 ThemeManager::Bad() { return current_ == Theme::Dark ? Hex(0xFF6B81) : Hex(0xD03050); }
ImVec4 ThemeManager::Muted() { return current_ == Theme::Dark ? Hex(0x9D9DA4) : Hex(0x66666E); }
ImVec4 ThemeManager::ClearColor() { return current_ == Theme::Dark ? Hex(0x1A1A1D) : Hex(0xF3F3F5); }

void ThemeManager::ApplyShape() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(14, 12);
    s.FramePadding = ImVec2(10, 6);
    s.CellPadding = ImVec2(8, 4);
    s.ItemSpacing = ImVec2(10, 8);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.IndentSpacing = 18;
    s.ScrollbarSize = 12;
    s.GrabMinSize = 12;
    s.WindowRounding = 0;
    s.ChildRounding = 10;
    s.FrameRounding = 6;
    s.PopupRounding = 8;
    s.ScrollbarRounding = 6;
    s.GrabRounding = 6;
    s.TabRounding = 6;
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 1;
    s.FrameBorderSize = 0;
    s.PopupBorderSize = 1;
    s.SeparatorTextBorderSize = 2;
    s.SeparatorTextPadding = ImVec2(0, 4);
    s.SelectableTextAlign = ImVec2(0.0f, 0.5f);
}

void ThemeManager::ApplyToImGui() {
    ImVec4* c = ImGui::GetStyle().Colors;
    const bool dark = current_ == Theme::Dark;

    const ImVec4 bg      = dark ? Hex(0x1A1A1D) : Hex(0xF3F3F5);
    const ImVec4 panel   = dark ? Hex(0x232327) : Hex(0xFFFFFF);
    const ImVec4 frame   = dark ? Hex(0x2F2F34) : Hex(0xE8E8EC);
    const ImVec4 frameHi = dark ? Hex(0x3A3A40) : Hex(0xDCDCE2);
    const ImVec4 frameAc = dark ? Hex(0x45454C) : Hex(0xD0D0D8);
    const ImVec4 border  = dark ? Hex(0x36363C) : Hex(0xD6D6DC);
    const ImVec4 text    = dark ? Hex(0xEDEDF0) : Hex(0x1D1D21);
    const ImVec4 accent  = Accent();
    const ImVec4 soft    = AccentSoft();

    c[ImGuiCol_Text]                  = text;
    c[ImGuiCol_TextDisabled]          = Muted();
    c[ImGuiCol_WindowBg]              = bg;
    c[ImGuiCol_ChildBg]               = panel;
    c[ImGuiCol_PopupBg]               = dark ? Hex(0x27272C, 0.98f) : Hex(0xFFFFFF, 0.98f);
    c[ImGuiCol_Border]                = border;
    c[ImGuiCol_BorderShadow]          = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]               = frame;
    c[ImGuiCol_FrameBgHovered]        = frameHi;
    c[ImGuiCol_FrameBgActive]         = frameAc;
    c[ImGuiCol_TitleBg]               = panel;
    c[ImGuiCol_TitleBgActive]         = panel;
    c[ImGuiCol_TitleBgCollapsed]      = panel;
    c[ImGuiCol_MenuBarBg]             = panel;
    c[ImGuiCol_ScrollbarBg]           = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]         = frameAc;
    c[ImGuiCol_ScrollbarGrabHovered]  = Hex(0x8E78B8);
    c[ImGuiCol_ScrollbarGrabActive]   = accent;
    c[ImGuiCol_CheckMark]             = soft;
    c[ImGuiCol_SliderGrab]            = accent;
    c[ImGuiCol_SliderGrabActive]      = soft;
    c[ImGuiCol_Button]                = dark ? Hex(0x8466B8) : Hex(0x8466B8);
    c[ImGuiCol_ButtonHovered]         = dark ? Hex(0x9A7FCC) : Hex(0x9A7FCC);
    c[ImGuiCol_ButtonActive]          = dark ? Hex(0x6F539F) : Hex(0x6F539F);
    c[ImGuiCol_Header]                = dark ? Hex(0xB79CED, 0.26f) : Hex(0x8466B8, 0.18f);
    c[ImGuiCol_HeaderHovered]         = dark ? Hex(0xB79CED, 0.16f) : Hex(0x8466B8, 0.10f);
    c[ImGuiCol_HeaderActive]          = dark ? Hex(0xB79CED, 0.34f) : Hex(0x8466B8, 0.24f);
    c[ImGuiCol_Separator]             = border;
    c[ImGuiCol_SeparatorHovered]      = accent;
    c[ImGuiCol_SeparatorActive]       = soft;
    c[ImGuiCol_ResizeGrip]            = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered]     = accent;
    c[ImGuiCol_ResizeGripActive]      = soft;
    c[ImGuiCol_Tab]                   = frame;
    c[ImGuiCol_TabHovered]            = dark ? Hex(0x9A7FCC) : Hex(0x9A7FCC);
    c[ImGuiCol_TabSelected]           = dark ? Hex(0x8466B8) : Hex(0x8466B8);
    c[ImGuiCol_TabSelectedOverline]   = soft;
    c[ImGuiCol_TabDimmed]             = frame;
    c[ImGuiCol_TabDimmedSelected]     = frameAc;
    c[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PlotLines]             = soft;
    c[ImGuiCol_PlotLinesHovered]      = accent;
    c[ImGuiCol_PlotHistogram]         = accent;
    c[ImGuiCol_PlotHistogramHovered]  = soft;
    c[ImGuiCol_TableHeaderBg]         = frame;
    c[ImGuiCol_TableBorderStrong]     = border;
    c[ImGuiCol_TableBorderLight]      = border;
    c[ImGuiCol_TableRowBg]            = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt]         = dark ? Hex(0xFFFFFF, 0.03f) : Hex(0x000000, 0.03f);
    c[ImGuiCol_TextSelectedBg]        = Hex(0xB79CED, 0.35f);
    c[ImGuiCol_DragDropTarget]        = soft;
    c[ImGuiCol_NavHighlight]          = soft;
    c[ImGuiCol_NavWindowingHighlight] = soft;
    c[ImGuiCol_NavWindowingDimBg]     = Hex(0x000000, 0.4f);
    c[ImGuiCol_ModalWindowDimBg]      = Hex(0x000000, 0.5f);
}
