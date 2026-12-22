#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <vector>
#include <cstdint>
#include <string>
#include <set>

#include "DeviceManager.h"
#include "Color.h"
#include "Logger.h"
#include "controllers/RyujinLCDController.h"
#include "ScreenRenderer.h"
#include "ScreenLayout.h"
#include "FontLoader.h"
#include "Effect.h"
#include "Profile.h"
#include "Config.h"
#include "Theme.h"
#include "Presets.h"
#include "Hotkeys.h"
#include "FanControl.h"
#include "Tray.h"
#include "Sync.h"
#include "AudioReactive.h"
#include "StatMapping.h"
#include "Platform.h"
#include "HardwareOutput.h"
#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/GigabyteIT5711.h"
#include "controllers/RyujinStream.h"
#include "sensors/HostSensors.h"
#include "Handover.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <thread>
#include <algorithm>
#include <cfloat>
#include <utility>

static void glfw_error_callback(int error, const char* description) {
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static GLuint screenTexture = 0;
static void UpdateScreenTexture(const std::vector<uint8_t>& rgb) {
    if (screenTexture == 0) {
        glGenTextures(1, &screenTexture);
        glBindTexture(GL_TEXTURE_2D, screenTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    glBindTexture(GL_TEXTURE_2D, screenTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, ScreenRenderer::Width, ScreenRenderer::Height,
                 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
}

// Saved in gui.txt, one "name=value" per line.
struct GuiSettings {
    float scale = 2.5f;  // UI size (owner, 2026-12-22: "ui/text need to be bigger"; was 2.0)
    bool loadLastProfile = true;
};

static GuiSettings LoadGuiSettings() {
    GuiSettings s;
    std::ifstream in(Config::ResolveForRead("gui.txt"));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("scale=", 0) == 0) {
            const float v = std::strtof(line.c_str() + 6, nullptr);
            if (v >= 0.75f && v <= 4.0f) s.scale = v;
        } else if (line.rfind("load_last_profile=", 0) == 0) {
            s.loadLastProfile = line[18] != '0';
        }
    }
    return s;
}

static void SaveGuiSettings(const GuiSettings& s) {
    std::ofstream out(Config::PathFor("gui.txt"));
    out << "scale=" << s.scale << "\nload_last_profile=" << (s.loadLastProfile ? 1 : 0) << "\n";
}

static ImFont* g_titleFont = nullptr;  // 1.45x the body text, for headings

// Fonts and spacing for `scale` (1.0 = 16 px text). Uses the system's UI font
// when it is there, else ImGui's built-in one. Call between frames.
static void ApplyUiScale(float scale, bool rebuildTexture) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    const float px = 16.0f * scale;
    const char* candidates[] = {
#ifdef _WIN32
        "C:\\Windows\\Fonts\\segoeui.ttf",
#endif
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    };
    const char* titleCandidates[] = {
#ifdef _WIN32
        "C:\\Windows\\Fonts\\segoeuib.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
#endif
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    };
    auto load = [&io](const char* const* paths, size_t n, float size) -> ImFont* {
        for (size_t i = 0; i < n; ++i) {
            std::error_code ec;
            if (std::filesystem::exists(paths[i], ec)) {
                if (ImFont* f = io.Fonts->AddFontFromFileTTF(paths[i], size)) return f;
            }
        }
        ImFontConfig cfg;
        cfg.SizePixels = size;
        return io.Fonts->AddFontDefault(&cfg);
    };
    load(candidates, sizeof(candidates) / sizeof(candidates[0]), px);  // first font = default
    g_titleFont = load(titleCandidates, sizeof(titleCandidates) / sizeof(titleCandidates[0]), px * 1.45f);

    ImGui::GetStyle() = ImGuiStyle();
    ThemeManager::ApplyShape();
    ThemeManager::ApplyToImGui();
    ImGui::GetStyle().ScaleAllSizes(scale);
    if (rebuildTexture) {
        ImGui_ImplOpenGL3_DestroyFontsTexture();
        ImGui_ImplOpenGL3_CreateFontsTexture();
    }
}

// ---- Small drawing helpers ------------------------------------------------

static void Heading(const char* text) {
    ImGui::PushFont(g_titleFont);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
}

static void Muted(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ThemeManager::Muted());
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// A coloured dot, vertically centred on the current text line.
static void Dot(const ImVec4& col) {
    const float h = ImGui::GetTextLineHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + h * 0.35f, p.y + h * 0.5f), h * 0.28f,
                                                ImGui::GetColorU32(col));
    ImGui::Dummy(ImVec2(h * 0.7f, h));
    ImGui::SameLine(0, h * 0.2f);
}

// Label on the left, control filling the rest of the row.
static void Row(const char* label, float labelWidth) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(labelWidth);
    ImGui::SetNextItemWidth(-FLT_MIN);
}

static bool SliderPercent(const char* id, float* v01) {
    float p = *v01 * 100.0f;
    if (ImGui::SliderFloat(id, &p, 0.0f, 100.0f, "%.0f%%")) {
        *v01 = p / 100.0f;
        return true;
    }
    return false;
}

static ImU32 ToU32(const Color& c) { return IM_COL32(c.r, c.g, c.b, 255); }

// What the GUI knows about who is driving a device right now.
struct DevState {
    std::string text;
    ImVec4 colour;
};

static bool g_backgroundRunning = false;  // refreshed every 2 s

static DevState StateOf(RGBDevice* d) {
    const DevState byStartup = g_backgroundRunning
                                   ? DevState{"Run by the startup copy", ThemeManager::AccentSoft()}
                                   : DevState{"Not driven: startup copy is off", ThemeManager::Warn()};
    if (auto* mb = dynamic_cast<GigabyteIT5711*>(d)) {
        if (mb->IsSimulated()) return {"Simulated", ThemeManager::Muted()};
        const auto st = mb->GetStatus();
        if (st.live) return {"Live from this window", ThemeManager::Good()};
        if (HardwareOutput::Enabled()) return {"Connecting...", ThemeManager::Warn()};
        return byStartup;
    }
    if (auto* xt = dynamic_cast<CorsairCommanderCoreXT*>(d)) {
        if (xt->IsSimulated()) return {"Simulated", ThemeManager::Muted()};
        const auto st = xt->GetStatus();
        if (st.safetyTripped) return {"Safety stop", ThemeManager::Bad()};
        if (st.live) return {"Live from this window", ThemeManager::Good()};
        if (HardwareOutput::Enabled()) return {"Connecting...", ThemeManager::Warn()};
        return byStartup;
    }
    if (dynamic_cast<RyujinLCDController*>(d)) return byStartup;
    if (d->GetType() == "DRAM") return byStartup;  // the GUI runs without admin, so RAM stays with the startup copy
    if (d->IsSimulated()) return {"Simulated", ThemeManager::Muted()};
    if (HardwareOutput::Enabled()) return {"Live from this window", ThemeManager::Good()};
    return byStartup;
}

// The owner's lighting colours, offered as one-click swatches.
struct Swatch {
    const char* name;
    Color colour;
};
static const Swatch kSwatches[] = {
    {"Purple #8000FF", Color(0x80, 0x00, 0xFF)},
    {"White", Color(0xFF, 0xFF, 0xFF)},
    {"Baby blue #89CFF0", Color(0x89, 0xCF, 0xF0)},
    {"Turquoise #40E0D0", Color(0x40, 0xE0, 0xD0)},
    {"Off", Color(0, 0, 0)},
};

int main(int, char**) {
    if (TrayIcon::ShowGuiWindow()) return 0;  // already open: bring that window up instead
    Platform::Initialize();
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return 1;

    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GuiSettings settings = LoadGuiSettings();
    float uiScale = settings.scale;
    int winW = static_cast<int>(1000 * uiScale), winH = static_cast<int>(700 * uiScale);
    if (const GLFWvidmode* mode = glfwGetVideoMode(glfwGetPrimaryMonitor())) {
        winW = std::min(winW, mode->width * 9 / 10);
        winH = std::min(winH, mode->height * 85 / 100);
    }
    GLFWwindow* window = glfwCreateWindow(winW, winH, "ClosedRGB", nullptr, nullptr);
    if (!window) return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;  // the layout is fixed; don't litter imgui.ini

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);
    ApplyUiScale(uiScale, false);  // the font texture is built on the first frame
    float pendingScale = 0.0f;

    DeviceManager manager;
    manager.DetectDevices();
    manager.LoadDefaults();
    manager.ApplyDefaults();
    // Start from the lighting ClosedRGB applies at login.
    {
        const std::string startup = Config::ProfilePath("Startup", true);
        std::error_code ec;
        if (std::filesystem::exists(startup, ec)) manager.LoadAndApplyProfile(startup);
    }
    // The background (startup) copy owns the Ryujin screen and the RAM; the
    // GUI only previews the screen and edits its setting.
    auto leaveScreenToStartupCopy = [&manager] {
        for (const auto& d : manager.GetDevices()) {
            if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                lcd->SetFollowSettings(false);
                lcd->SetScreenMode(RyujinLCDController::ScreenMode::Off);
            }
        }
    };
    leaveScreenToStartupCopy();
    auto hostSensors = HostSensors::Open();
    int screenModeIndex = static_cast<int>(RyujinLCDController::ConfiguredScreenMode());

    std::string statusLine;
    double statusUntil = 0.0;
    auto setStatus = [&](const std::string& s) {
        statusLine = s;
        statusUntil = glfwGetTime() + 8.0;
    };

    SyncManager sync;
    StubAudioSource audioStub;
    AudioReactiveEffect audioEffect;
    audioEffect.SetSource(&audioStub);
    StatColorMapper statMapper;

    std::string lastProfile = Config::GetLastProfile();
    if (settings.loadLastProfile && !lastProfile.empty()) {
        manager.LoadAndApplyProfile(Config::ProfilePath(lastProfile, true));
    }

    float globalColor[3] = {0x80 / 255.0f, 0.0f, 1.0f};
    float deviceColor[3] = {0x80 / 255.0f, 0.0f, 1.0f};
    int selected = -1;        // -1 = "All devices"
    int colourFor = -2;       // device whose colour is loaded into deviceColor
    std::set<int> multiSelected;  // sync-group members
    bool autoUpdateEffects = true;
    bool darkTheme = true;
    bool useAudioReactive = false;
    bool useStatMapping = false;
    double lastAudioUpdate = 0.0;
    double lastBackgroundCheck = -10.0;
    // PC readings for the screen preview and "Colour from temperature", at most
    // twice a second (the CPU load is measured between two reads).
    HostReadings hostNow;
    double lastHostRead = -10.0;
    auto readHost = [&]() -> const HostReadings& {
        if (glfwGetTime() - lastHostRead > 0.45) {
            lastHostRead = glfwGetTime();
            hostNow = hostSensors->Read();
        }
        return hostNow;
    };

    auto effects = EffectManager::GetBuiltInEffects();
    int globalEffect = 0;
    float globalBrightness = 1.0f;
    float globalHue = 0.0f;
    float globalSaturation = 1.0f;
    float globalSpeed = 1.0f;
    bool globalReverse = false;
    char profileName[64] = "MyProfile";
    char effectPresetName[64] = "MyEffect";
    char screenPresetName[64] = "MyScreen";
    char syncGroupName[64] = "Main";
    char logoText[32] = "ROG";

    auto layouts = ScreenLayoutManager::GetAvailable();
    int currentLayout = 0;
    char customText[64] = "ClosedRGB";

    auto fonts = ScreenLayoutManager::GetFonts();
    int currentFont = 0;
    float fontScale = 1.0f;
    ScreenStyle screenStyle;

    auto freeFonts = FontLoader::GetAvailableFonts();
    int currentFreeFont = 0;

    auto gauges = ScreenLayoutManager::GetGauges();
    int currentGauge = 0;

    auto rogVariants = ScreenLayoutManager::GetROGVariants();
    int currentROGVariant = 0;

    int positionIndex = 0;
    const char* positions[] = {"Front", "Rear", "Left", "Right", "Top", "Bottom", "Center"};

    std::set<Metric> selectedMetrics = {
        Metric::CpuTemp, Metric::CpuClock,
        Metric::GpuTemp, Metric::GpuClock,
        Metric::RamUsage, Metric::Fps
    };

    const Metric allMetrics[] = {
        Metric::CpuTemp, Metric::CpuUsage, Metric::CpuClock,
        Metric::GpuTemp, Metric::GpuUsage, Metric::GpuClock,
        Metric::RamUsage, Metric::RamTemp, Metric::RamClock,
        Metric::LiquidTemp, Metric::PumpRpm, Metric::Fps
    };

    auto forEachLcd = [&manager](auto&& fn) {
        for (const auto& d : manager.GetDevices()) {
            if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) fn(*lcd);
        }
    };

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (pendingScale > 0.0f) {
            uiScale = pendingScale;
            pendingScale = 0.0f;
            ApplyUiScale(uiScale, true);
            settings.scale = uiScale;
            SaveGuiSettings(settings);
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (glfwGetTime() - lastBackgroundCheck > 2.0) {
            lastBackgroundCheck = glfwGetTime();
            g_backgroundRunning = Handover::BackgroundRunning();
        }

        const ImGuiStyle& style = ImGui::GetStyle();
        const auto& devices = manager.GetDevices();
        const float labelW = 150.0f * uiScale;
        if (selected >= static_cast<int>(devices.size())) selected = -1;

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("ClosedRGB", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);

        // ---- Top bar: name, who is driving the lights, reconnect ----------
        ImGui::PushFont(g_titleFont);
        ImGui::TextColored(ThemeManager::Accent(), "Closed");
        ImGui::SameLine(0, 0);
        ImGui::TextColored(ThemeManager::AccentSoft(), "RGB");
        ImGui::PopFont();
        ImGui::SameLine(0, 24 * uiScale);
        {
            // Centre the smaller status text on the title line.
            const float dy = (g_titleFont->FontSize - ImGui::GetFontSize()) * 0.5f;
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + dy);
            const bool live = HardwareOutput::Enabled();
            Dot(live ? ThemeManager::Good() : g_backgroundRunning ? ThemeManager::AccentSoft() : ThemeManager::Warn());
            ImGui::TextUnformatted(live                  ? "This window is driving the pump and motherboard lights"
                                   : g_backgroundRunning ? "Your startup lighting is running"
                                                         : "The startup copy is not running. Sign in again or run install.bat.");
            if (!statusLine.empty() && glfwGetTime() < statusUntil) {
                ImGui::SameLine(0, 24 * uiScale);
                ImGui::TextColored(ThemeManager::Good(), "%s", statusLine.c_str());
            }
            const float btnW = ImGui::CalcTextSize("Reconnect devices").x + style.FramePadding.x * 2;
            ImGui::SameLine(ImGui::GetContentRegionMax().x - btnW);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() - dy * 0.5f);
            if (ImGui::Button("Reconnect devices")) {
                // The startup copy reopens the real devices; this window looks again too.
                const bool asked = g_backgroundRunning && Handover::RequestReconnect();
                manager.DetectDevices();
                leaveScreenToStartupCopy();
                selected = -1;
                colourFor = -2;
                multiSelected.clear();
                setStatus(asked ? "Reconnecting every device." : "Looked for devices again.");
            }
        }
        ImGui::Spacing();

        // ---- Left: device list --------------------------------------------
        const float leftW = std::min(400.0f * uiScale, ImGui::GetContentRegionAvail().x * 0.38f);
        ImGui::BeginChild("devices", ImVec2(leftW, 0), true);
        Heading("Devices");
        ImGui::Spacing();
        {
            const float lineH = ImGui::GetTextLineHeight();
            const float cardH = lineH * 2 + style.ItemInnerSpacing.y + style.FramePadding.y * 2;
            const float swatch = lineH * 0.9f;
            auto card = [&](int index, const std::string& name, const DevState& state,
                            const std::vector<Color>& colours) {
                ImGui::PushID(index);
                const ImVec2 start = ImGui::GetCursorPos();
                if (ImGui::Selectable("##card", selected == index, ImGuiSelectableFlags_AllowOverlap,
                                      ImVec2(0, cardH))) {
                    selected = index;
                }
                const ImVec2 end = ImGui::GetCursorPos();
                const ImVec2 rectMax = ImGui::GetItemRectMax();
                ImGui::SetCursorPos(ImVec2(start.x + style.FramePadding.x, start.y + style.FramePadding.y));
                ImGui::TextUnformatted(name.c_str());
                ImGui::SetCursorPos(ImVec2(start.x + style.FramePadding.x,
                                           start.y + style.FramePadding.y + lineH + style.ItemInnerSpacing.y));
                Dot(state.colour);
                ImGui::PushStyleColor(ImGuiCol_Text, ThemeManager::Muted());
                ImGui::TextUnformatted(state.text.c_str());
                ImGui::PopStyleColor();
                // Current colours, right-aligned on the name line.
                ImDrawList* dl = ImGui::GetWindowDrawList();
                float x = rectMax.x - style.FramePadding.x - swatch;
                const float y = rectMax.y - cardH + style.FramePadding.y + (lineH - swatch) * 0.5f;
                const size_t n = std::min<size_t>(colours.size(), 4);
                for (size_t k = n; k-- > 0;) {
                    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + swatch, y + swatch), ToU32(colours[k]),
                                      swatch * 0.3f);
                    dl->AddRect(ImVec2(x, y), ImVec2(x + swatch, y + swatch),
                                ImGui::GetColorU32(ImGuiCol_Border), swatch * 0.3f);
                    x -= swatch + 4 * uiScale;
                }
                ImGui::SetCursorPos(end);
                ImGui::PopID();
            };

            const bool live = HardwareOutput::Enabled();
            card(-1, "All devices",
                 {std::to_string(devices.size()) + " found", live ? ThemeManager::Good() : ThemeManager::AccentSoft()},
                 {});
            ImGui::Separator();
            for (size_t i = 0; i < devices.size(); ++i) {
                const Effect e = manager.GetEffect(static_cast<int>(i));
                std::vector<Color> colours = e.palette.empty() ? std::vector<Color>{e.color} : e.palette;
                if (dynamic_cast<RyujinLCDController*>(devices[i].get())) colours.clear();
                card(static_cast<int>(i), devices[i]->GetName(), StateOf(devices[i].get()), colours);
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // ---- Right: tabs ------------------------------------------------------
        ImGui::BeginChild("main", ImVec2(0, 0), true);
        if (ImGui::BeginTabBar("tabs")) {

            // ======== Lighting ========
            if (ImGui::BeginTabItem("Lighting")) {
                ImGui::Spacing();
                RGBDevice* dev = selected >= 0 ? devices[selected].get() : nullptr;
                Heading(dev ? dev->GetName().c_str() : "All devices");
                if (dev) {
                    const DevState st = StateOf(dev);
                    Dot(st.colour);
                    ImGui::TextColored(ThemeManager::Muted(), "%s  ·  %s", dev->GetType().c_str(), st.text.c_str());
                } else {
                    Muted("Changes here go to every device at once. Pick a device on the left to change just that one.");
                }

                // Device details.
                if (auto* mb = dynamic_cast<GigabyteIT5711*>(dev)) {
                    const auto st = mb->GetStatus();
                    if (st.live) ImGui::TextColored(ThemeManager::Muted(), "%s, firmware %s",
                                                    st.productName.c_str(), st.firmware.c_str());
                    Muted("ARGB headers (fan and GPUs). The 12 V RGB header is left alone.");
                    if (!st.lastError.empty()) ImGui::TextColored(ThemeManager::Bad(), "Last error: %s", st.lastError.c_str());
                }
                if (auto* xt = dynamic_cast<CorsairCommanderCoreXT*>(dev)) {
                    const auto st = xt->GetStatus();
                    if (st.safetyTripped) {
                        ImGui::TextColored(ThemeManager::Bad(), "Safety stop: a fan stopped. The Commander is back in hardware mode.");
                    }
                    if (ImGui::BeginTable("xt", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                        for (size_t i = 0; i < st.fanRpm.size(); ++i) {
                            const bool conn = i < st.fanConnected.size() ? st.fanConnected[i] : true;
                            if (!conn) continue;
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::Text("Port %d", static_cast<int>(i + 1));
                            ImGui::TableNextColumn();
                            ImGui::Text("%d RPM", st.fanRpm[i]);
                        }
                        for (size_t i = 0; i < st.probeTempsC.size(); ++i) {
                            if (st.probeTempsC[i] != st.probeTempsC[i]) continue;  // NaN
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::Text("Probe %d", static_cast<int>(i + 1));
                            ImGui::TableNextColumn();
                            ImGui::Text("%.1f °C", st.probeTempsC[i]);
                        }
                        ImGui::EndTable();
                    }
                    if (st.live) {
                        ImGui::TextColored(st.fansAtMax ? ThemeManager::Good() : ThemeManager::Warn(), "%s",
                                           st.fansAtMax ? "Pump and fan ports fixed at 100%"
                                                        : "Fan ports not confirmed at 100%");
                    } else {
                        Muted("Pump and fan ports stay fixed at 100%.");
                    }
                    if (!st.lastError.empty()) ImGui::TextColored(ThemeManager::Bad(), "Last error: %s", st.lastError.c_str());
                }

                if (dynamic_cast<RyujinLCDController*>(dev)) {
                    ImGui::Spacing();
                    Muted("This is the cooler's screen. Set it up on the Cooler screen tab.");
                } else {
                    // Colour.
                    if (dev && colourFor != selected) {
                        const Color c = manager.GetEffect(selected).color;
                        deviceColor[0] = c.r / 255.0f;
                        deviceColor[1] = c.g / 255.0f;
                        deviceColor[2] = c.b / 255.0f;
                        colourFor = selected;
                    }
                    float* colour = dev ? deviceColor : globalColor;
                    auto applyColour = [&] {
                        const uint8_t r = static_cast<uint8_t>(colour[0] * 255 + 0.5f);
                        const uint8_t g = static_cast<uint8_t>(colour[1] * 255 + 0.5f);
                        const uint8_t b = static_cast<uint8_t>(colour[2] * 255 + 0.5f);
                        if (dev) manager.SetColor(selected, r, g, b);
                        else manager.SetAllColor(r, g, b);
                    };

                    ImGui::Spacing();
                    ImGui::SeparatorText("Colour");
                    Row("Colour", labelW);
                    if (ImGui::ColorEdit3("##colour", colour,
                                          ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_PickerHueWheel)) {
                        applyColour();
                    }
                    Row("Quick pick", labelW);
                    ImGui::NewLine();
                    ImGui::SameLine(labelW);
                    const float sw = ImGui::GetFrameHeight() * 1.3f;
                    for (const auto& s : kSwatches) {
                        ImGui::PushID(s.name);
                        const ImVec4 v(s.colour.r / 255.0f, s.colour.g / 255.0f, s.colour.b / 255.0f, 1.0f);
                        if (ImGui::ColorButton(s.name, v, ImGuiColorEditFlags_NoAlpha, ImVec2(sw, sw))) {
                            colour[0] = v.x;
                            colour[1] = v.y;
                            colour[2] = v.z;
                            applyColour();
                        }
                        ImGui::PopID();
                        ImGui::SameLine();
                    }
                    ImGui::NewLine();

                    // Effect.
                    ImGui::Spacing();
                    ImGui::SeparatorText("Effect");
                    if (dev) {
                        const Effect current = manager.GetEffect(selected);
                        int idx = 0;
                        for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
                            if (effects[i].name == current.name) { idx = i; break; }
                        }
                        Row("Effect", labelW);
                        if (ImGui::BeginCombo("##deviceeffect", effects[idx].name.c_str())) {
                            for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
                                if (ImGui::Selectable(effects[i].name.c_str(), idx == i)) {
                                    Effect e = effects[i];
                                    e.brightness = current.brightness;
                                    e.hue = current.hue;
                                    e.saturation = current.saturation;
                                    e.speed = current.speed;
                                    e.reverse = current.reverse;
                                    manager.SetEffect(selected, e);
                                }
                                if (idx == i) ImGui::SetItemDefaultFocus();
                            }
                            ImGui::EndCombo();
                        }
                        float v = current.brightness;
                        Row("Brightness", labelW);
                        if (SliderPercent("##bright", &v)) manager.SetBrightness(selected, v);
                        float spd = current.speed;
                        Row("Speed", labelW);
                        if (ImGui::SliderFloat("##speed", &spd, 0.1f, 5.0f, "%.1fx")) {
                            Effect e = current;
                            e.speed = spd;
                            manager.SetEffect(selected, e);
                        }
                        v = current.saturation;
                        Row("Saturation", labelW);
                        if (SliderPercent("##sat", &v)) manager.SetSaturation(selected, v);
                        float deg = current.hue * 360.0f;
                        Row("Hue shift", labelW);
                        if (ImGui::SliderFloat("##hue", &deg, 0.0f, 360.0f, "%.0f°")) manager.SetHue(selected, deg / 360.0f);
                        bool rev = current.reverse;
                        Row("Reverse", labelW);
                        if (ImGui::Checkbox("##rev", &rev)) manager.SetReverse(selected, rev);
                    } else {
                        auto applyGlobalEffect = [&] {
                            Effect e = effects[globalEffect];
                            e.brightness = globalBrightness;
                            e.hue = globalHue;
                            e.saturation = globalSaturation;
                            e.speed = globalSpeed;
                            e.reverse = globalReverse;
                            manager.SetAllEffect(e);
                        };
                        Row("Effect", labelW);
                        if (ImGui::BeginCombo("##globaleffect", effects[globalEffect].name.c_str())) {
                            for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
                                if (ImGui::Selectable(effects[i].name.c_str(), globalEffect == i)) {
                                    globalEffect = i;
                                    applyGlobalEffect();
                                }
                                if (globalEffect == i) ImGui::SetItemDefaultFocus();
                            }
                            ImGui::EndCombo();
                        }
                        Row("Brightness", labelW);
                        if (SliderPercent("##gbright", &globalBrightness)) manager.SetAllBrightness(globalBrightness);
                        Row("Speed", labelW);
                        if (ImGui::SliderFloat("##gspeed", &globalSpeed, 0.1f, 5.0f, "%.1fx")) applyGlobalEffect();
                        Row("Saturation", labelW);
                        if (SliderPercent("##gsat", &globalSaturation)) manager.SetAllSaturation(globalSaturation);
                        float deg = globalHue * 360.0f;
                        Row("Hue shift", labelW);
                        if (ImGui::SliderFloat("##ghue", &deg, 0.0f, 360.0f, "%.0f°")) {
                            globalHue = deg / 360.0f;
                            manager.SetAllHue(globalHue);
                        }
                        Row("Reverse", labelW);
                        if (ImGui::Checkbox("##grev", &globalReverse)) manager.SetAllReverse(globalReverse);
                    }
                }

                // Apply.
                ImGui::Spacing();
                ImGui::SeparatorText("Apply");
                bool liveOutput = HardwareOutput::Enabled();
                if (ImGui::Checkbox("Show changes on my PC live", &liveOutput)) {
                    if (liveOutput) {
                        // Ask the background copy to pause its USB lighting first.
                        Handover::SetGuiHasLighting(true);
                        std::this_thread::sleep_for(std::chrono::milliseconds(800));
                        HardwareOutput::SetEnabled(true);
                    } else {
                        HardwareOutput::SetEnabled(false);
                        Handover::SetGuiHasLighting(false);  // the background restores the startup lighting
                    }
                    LOG_INFO("Hardware output " << (liveOutput ? "ON" : "OFF (dry run)"));
                }
                Muted(liveOutput
                          ? "The pump and motherboard lights follow this window. Untick to go back to your startup lighting. "
                            "RAM and the cooler screen stay with the startup copy."
                          : "Off: changes are only previewed here, and your startup lighting keeps running.");
                ImGui::Spacing();
                if (ImGui::Button("Save as startup lighting")) {
                    const bool ok = manager.SaveProfile(Config::ProfilePath("Startup", false), "Startup");
                    setStatus(ok ? "Saved. The startup copy uses it within a few seconds."
                                 : "Could not save the startup lighting.");
                }
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(ThemeManager::Muted(), "Shown at every login, RAM included.");
                ImGui::EndTabItem();
            }

            // ======== Cooler screen ========
            if (ImGui::BeginTabItem("Cooler screen")) {
                ImGui::Spacing();
                Heading("Ryujin screen");
                const char* modes[] = {"Off (leave it to other programs)", "Text page", "ClosedRGB live screen"};
                Row("On the cooler", labelW);
                if (ImGui::Combo("##screenmode", &screenModeIndex, modes, 3)) {
                    const auto m = static_cast<RyujinLCDController::ScreenMode>(screenModeIndex);
                    setStatus(RyujinLCDController::SaveScreenMode(m)
                                  ? "Screen setting saved. The cooler switches within a few seconds."
                                  : "Could not save the screen setting.");
                }
                ImGui::Spacing();

                static double lastLivePreview = -10.0;
                if (glfwGetTime() - lastLivePreview > 0.5) {  // same rate as the cooler
                    lastLivePreview = glfwGetTime();
                    const HostReadings& host = readHost();
                    const std::time_t t = std::time(nullptr);
                    std::tm local{};
#ifdef _WIN32
                    localtime_s(&local, &t);
#else
                    localtime_r(&t, &local);
#endif
                    static int previewFrame = 0;
                    previewFrame = (previewFrame + 1) % 1000000;
                    UpdateScreenTexture(StatsScreen(host, local, previewFrame).Rgb());
                }
                if (screenTexture != 0) {
                    // Fit the 320x240 preview to the panel, up to 1.5x the UI size.
                    float w = std::min(ImGui::GetContentRegionAvail().x, ScreenRenderer::Width * uiScale * 1.5f);
                    float h = w * ScreenRenderer::Height / ScreenRenderer::Width;
                    const ImVec2 p = ImGui::GetCursorScreenPos();
                    const float pad = 6 * uiScale;
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + w, p.y + h),
                                                              IM_COL32(0, 0, 0, 255), 14 * uiScale);
                    ImGui::GetWindowDrawList()->AddRect(ImVec2(p.x, p.y), ImVec2(p.x + w, p.y + h),
                                                        ImGui::GetColorU32(ThemeManager::Accent()), 14 * uiScale,
                                                        0, 2 * uiScale);
                    ImGui::SetCursorScreenPos(ImVec2(p.x + pad, p.y + pad));
                    ImGui::Image((ImTextureID)(intptr_t)screenTexture, ImVec2(w - 2 * pad, h - 2 * pad));
                    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + style.ItemSpacing.y));
                    Muted("Live preview of the ClosedRGB screen. The CPU temperature needs Administrator rights, "
                          "so it may show -- here; the cooler itself shows it.");
                }
                ImGui::Spacing();
                if (ImGui::CollapsingHeader("Older screen layouts (preview only, not sent to the cooler)")) {
                    Row("Layout", labelW);
                    if (ImGui::BeginCombo("##layout", ScreenLayoutManager::GetName(layouts[currentLayout]).c_str())) {
                        for (int i = 0; i < static_cast<int>(layouts.size()); ++i) {
                            if (ImGui::Selectable(ScreenLayoutManager::GetName(layouts[i]).c_str(), currentLayout == i)) {
                                currentLayout = i;
                                forEachLcd([&](RyujinLCDController& l) { l.SetLayout(layouts[i]); });
                            }
                        }
                        ImGui::EndCombo();
                    }
                    if (layouts[currentLayout] == ScreenLayout::ROGGrid) {
                        Row("ROG variant", labelW);
                        if (ImGui::BeginCombo("##rogvar", ScreenLayoutManager::GetROGVariantName(rogVariants[currentROGVariant]).c_str())) {
                            for (int i = 0; i < static_cast<int>(rogVariants.size()); ++i) {
                                if (ImGui::Selectable(ScreenLayoutManager::GetROGVariantName(rogVariants[i]).c_str(), currentROGVariant == i)) {
                                    currentROGVariant = i;
                                    screenStyle.rogVariant = rogVariants[i];
                                    forEachLcd([&](RyujinLCDController& l) { l.SetStyle(screenStyle); });
                                }
                            }
                            ImGui::EndCombo();
                        }
                        Row("Logo text", labelW);
                        if (ImGui::InputText("##logo", logoText, sizeof(logoText))) {
                            screenStyle.logoText = logoText;
                            forEachLcd([&](RyujinLCDController& l) { l.SetStyle(screenStyle); });
                        }
                    }
                    if (layouts[currentLayout] == ScreenLayout::Gauges || layouts[currentLayout] == ScreenLayout::Dials) {
                        Row("Gauge style", labelW);
                        if (ImGui::BeginCombo("##gauge", ScreenLayoutManager::GetGaugeName(gauges[currentGauge]).c_str())) {
                            for (int i = 0; i < static_cast<int>(gauges.size()); ++i) {
                                if (ImGui::Selectable(ScreenLayoutManager::GetGaugeName(gauges[i]).c_str(), currentGauge == i)) {
                                    currentGauge = i;
                                    screenStyle.gauge = gauges[i];
                                    forEachLcd([&](RyujinLCDController& l) { l.SetStyle(screenStyle); });
                                }
                            }
                            ImGui::EndCombo();
                        }
                    }
                    Row("Font", labelW);
                    if (ImGui::BeginCombo("##font", ScreenLayoutManager::GetFontName(fonts[currentFont]).c_str())) {
                        for (int i = 0; i < static_cast<int>(fonts.size()); ++i) {
                            if (ImGui::Selectable(ScreenLayoutManager::GetFontName(fonts[i]).c_str(), currentFont == i)) {
                                currentFont = i;
                                screenStyle.font = fonts[i];
                                forEachLcd([&](RyujinLCDController& l) { l.SetStyle(screenStyle); });
                            }
                        }
                        ImGui::EndCombo();
                    }
                    if (fonts[currentFont] == FontStyle::FreeFontMode) {
                        Row("Free font", labelW);
                        if (ImGui::BeginCombo("##freefont", freeFonts[currentFreeFont].name.c_str())) {
                            for (int i = 0; i < static_cast<int>(freeFonts.size()); ++i) {
                                if (ImGui::Selectable(freeFonts[i].name.c_str(), currentFreeFont == i)) {
                                    currentFreeFont = i;
                                    screenStyle.freeFont = freeFonts[i].id;
                                    FontLoader::LoadFont(freeFonts[i].id);
                                    forEachLcd([&](RyujinLCDController& l) { l.SetStyle(screenStyle); });
                                }
                            }
                            ImGui::EndCombo();
                        }
                    }
                    Row("Font scale", labelW);
                    if (ImGui::SliderFloat("##fontscale", &fontScale, 0.5f, 2.0f, "%.1fx")) {
                        screenStyle.fontScale = fontScale;
                        forEachLcd([&](RyujinLCDController& l) { l.SetStyle(screenStyle); });
                    }
                    if (layouts[currentLayout] == ScreenLayout::CustomText) {
                        Row("Custom text", labelW);
                        if (ImGui::InputText("##customtext", customText, sizeof(customText))) {
                            forEachLcd([&](RyujinLCDController& l) { l.SetCustomText(customText); });
                        }
                    }
                    if (layouts[currentLayout] == ScreenLayout::CustomMix) {
                        ImGui::TextUnformatted("Metrics");
                        bool changed = false;
                        for (Metric m : allMetrics) {
                            bool enabled = selectedMetrics.count(m) > 0;
                            if (ImGui::Checkbox(ScreenLayoutManager::GetMetricName(m).c_str(), &enabled)) {
                                if (enabled) selectedMetrics.insert(m);
                                else selectedMetrics.erase(m);
                                changed = true;
                            }
                        }
                        if (changed) forEachLcd([&](RyujinLCDController& l) { l.SetSelectedMetrics(selectedMetrics); });
                    }
                    Row("Screen preset", labelW);
                    ImGui::InputText("##spname", screenPresetName, sizeof(screenPresetName));
                    ImGui::NewLine();
                    ImGui::SameLine(labelW);
                    if (ImGui::Button("Save preset")) {
                        ScreenPreset sp;
                        sp.name = screenPresetName;
                        sp.layout = layouts[currentLayout];
                        sp.style = screenStyle;
                        sp.metrics = selectedMetrics;
                        sp.customText = customText;
                        setStatus(PresetManager::SaveScreenPreset(PresetManager::ScreenPresetPath(screenPresetName), sp)
                                      ? "Screen preset saved."
                                      : "Could not save the screen preset.");
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Load preset")) {
                        ScreenPreset sp;
                        if (PresetManager::LoadScreenPreset(PresetManager::ScreenPresetPath(screenPresetName), sp)) {
                            forEachLcd([&](RyujinLCDController& l) {
                                l.SetLayout(sp.layout);
                                l.SetStyle(sp.style);
                                l.SetSelectedMetrics(sp.metrics);
                                l.SetCustomText(sp.customText);
                            });
                        }
                    }
                }
                ImGui::EndTabItem();
            }

            // ======== Profiles ========
            if (ImGui::BeginTabItem("Profiles")) {
                ImGui::Spacing();
                Heading("Profiles");
                Muted("A profile stores the colours and effects of every device. "
                      "\"Save as startup lighting\" on the Lighting tab is the one used at login.");
                ImGui::Spacing();
                ImGui::SeparatorText("Lighting profile");
                Row("Name", labelW);
                ImGui::InputText("##profile", profileName, sizeof(profileName));
                ImGui::NewLine();
                ImGui::SameLine(labelW);
                if (ImGui::Button("Save profile")) {
                    if (manager.SaveProfile(Config::ProfilePath(profileName, false), profileName)) {
                        Config::SetLastProfile(profileName);
                        setStatus(std::string("Saved profile ") + profileName + ".");
                    } else {
                        setStatus("Could not save the profile.");
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Load profile")) {
                    if (manager.LoadAndApplyProfile(Config::ProfilePath(profileName, true))) {
                        Config::SetLastProfile(profileName);
                        colourFor = -2;
                        setStatus(std::string("Loaded profile ") + profileName + ".");
                    } else {
                        setStatus("No profile with that name.");
                    }
                }
                ImGui::NewLine();
                ImGui::SameLine(labelW);
                if (ImGui::Checkbox("Load last profile when this window opens", &settings.loadLastProfile))
                    SaveGuiSettings(settings);

                ImGui::Spacing();
                ImGui::SeparatorText("Effect preset");
                Row("Name", labelW);
                ImGui::InputText("##epname", effectPresetName, sizeof(effectPresetName));
                ImGui::NewLine();
                ImGui::SameLine(labelW);
                if (ImGui::Button("Save effect")) {
                    EffectPreset p;
                    p.name = effectPresetName;
                    p.effect = effects[globalEffect];
                    p.effect.brightness = globalBrightness;
                    p.effect.hue = globalHue;
                    p.effect.saturation = globalSaturation;
                    p.effect.speed = globalSpeed;
                    p.effect.reverse = globalReverse;
                    setStatus(PresetManager::SaveEffectPreset(PresetManager::EffectPresetPath(effectPresetName), p)
                                  ? "Effect saved."
                                  : "Could not save the effect. Use letters, digits, spaces, - _ or . in the name.");
                }
                ImGui::SameLine();
                if (ImGui::Button("Load effect")) {
                    EffectPreset p;
                    if (PresetManager::LoadEffectPreset(PresetManager::EffectPresetPath(effectPresetName), p)) {
                        manager.SetAllEffect(p.effect);
                        setStatus("Effect loaded on all devices.");
                    } else {
                        setStatus("No effect with that name.");
                    }
                }

                ImGui::Spacing();
                ImGui::SeparatorText("Backup");
                Muted(("Copies every profile, preset and setting to " + Config::BackupDir() +
                       ". Restoring replaces the current ones, startup lighting included.").c_str());
                if (ImGui::Button("Back up settings")) {
                    setStatus(Config::Backup() ? "Settings backed up." : "Could not back up the settings.");
                }
                ImGui::SameLine();
                if (ImGui::Button("Restore settings")) {
                    if (Config::RestoreBackup()) {
                        if (manager.LoadDefaults()) manager.ApplyDefaults();
                        manager.LoadAndApplyProfile(Config::ProfilePath("Startup", true));
                        const GuiSettings restored = LoadGuiSettings();
                        if (restored.scale != uiScale) pendingScale = restored.scale;
                        settings = restored;
                        screenModeIndex = static_cast<int>(RyujinLCDController::ConfiguredScreenMode());
                        colourFor = -2;
                        setStatus("Settings restored.");
                    } else {
                        setStatus("Could not restore: there is no backup, or a file could not be written.");
                    }
                }
                ImGui::EndTabItem();
            }

            // ======== Settings ========
            if (ImGui::BeginTabItem("Settings")) {
                ImGui::Spacing();
                Heading("Settings");
                ImGui::SeparatorText("Appearance");
                {
                    static const float kSizes[] = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.25f, 2.5f, 2.75f, 3.0f, 3.5f, 4.0f};
                    char label[16];
                    std::snprintf(label, sizeof(label), "%d%%", static_cast<int>(uiScale * 100 + 0.5f));
                    Row("UI size", labelW);
                    if (ImGui::BeginCombo("##uisize", label)) {
                        for (float v : kSizes) {
                            char item[16];
                            std::snprintf(item, sizeof(item), "%d%%", static_cast<int>(v * 100 + 0.5f));
                            if (ImGui::Selectable(item, v == uiScale)) pendingScale = v;
                        }
                        ImGui::EndCombo();
                    }
                    int themeIdx = darkTheme ? 0 : 1;
                    const char* themes[] = {"Dark", "Light"};
                    Row("Theme", labelW);
                    if (ImGui::Combo("##theme", &themeIdx, themes, 2)) {
                        darkTheme = themeIdx == 0;
                        ThemeManager::SetTheme(darkTheme ? Theme::Dark : Theme::Light);
                    }
                }
                ImGui::SeparatorText("Window");
                Muted("The startup copy keeps your lighting running from its icon in the taskbar's notification area. "
                      "You can close this window; click the icon to open it again.");
                ImGui::Checkbox("Animate effects in this window", &autoUpdateEffects);

                ImGui::SeparatorText("Experimental");
                if (ImGui::Checkbox("Colour from temperature (blue 30 °C to red 90 °C)", &useStatMapping) && useStatMapping &&
                    !readHost().cpuC && !hostNow.gpuC) {
                    useStatMapping = false;
                    setStatus("No CPU or GPU temperature available.");
                }
                Muted("Uses the CPU temperature when this window can read it, otherwise the GPU's.");
                ImGui::Checkbox("Audio demo (made-up beat, does not listen to sound yet)", &useAudioReactive);
                Muted("Sync groups are not used by the effects yet.");
                Row("Sync group", labelW);
                ImGui::InputText("##sgname", syncGroupName, sizeof(syncGroupName));
                for (size_t i = 0; i < devices.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    bool in = multiSelected.count(static_cast<int>(i)) > 0;
                    ImGui::NewLine();
                    ImGui::SameLine(labelW);
                    if (ImGui::Checkbox(devices[i]->GetName().c_str(), &in)) {
                        if (in) multiSelected.insert(static_cast<int>(i));
                        else multiSelected.erase(static_cast<int>(i));
                    }
                    ImGui::PopID();
                }
                ImGui::NewLine();
                ImGui::SameLine(labelW);
                if (ImGui::Button("Add sync group")) {
                    SyncGroup g;
                    g.name = syncGroupName;
                    for (int idx : multiSelected) g.deviceIndices.insert(idx);
                    sync.AddGroup(g);
                    setStatus("Sync group added.");
                }
                if (selected >= 0) {
                    Row("Position", labelW);
                    ImGui::Combo("##position", &positionIndex, positions, 7);
                    ImGui::NewLine();
                    ImGui::SameLine(labelW);
                    if (ImGui::Button("Set position of selected device")) {
                        sync.SetPosition(selected, static_cast<DevicePosition>(positionIndex), 0.5f, 0.5f);
                    }
                }
                ImGui::EndTabItem();
            }

            // ======== Log ========
            if (ImGui::BeginTabItem("Log")) {
                ImGui::Spacing();
                if (ImGui::Button("Clear log")) LogBuffer::Clear();
                ImGui::BeginChild("logview", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
                for (const auto& line : LogBuffer::GetRecent(200)) ImGui::TextUnformatted(line.c_str());
                if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndChild();
        ImGui::End();

        // ---- Per-frame work -------------------------------------------------
        const double now = glfwGetTime();
        if (useAudioReactive && (now - lastAudioUpdate) > 0.05) {
            Color c = audioEffect.Update(0.05f);
            manager.SetAllColor(c.r, c.g, c.b);
            lastAudioUpdate = now;
        }
        if (useStatMapping) {
            const HostReadings& host = readHost();
            if (host.cpuC || host.gpuC) {
                SystemStats stats;
                stats.cpuTempC = host.cpuC ? *host.cpuC : *host.gpuC;
                const Color c = statMapper.Map(stats);
                manager.SetAllColor(c.r, c.g, c.b);
            }
        }
        if (autoUpdateEffects) manager.UpdateEffects();
        sync.Advance(0.016f);

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        const ImVec4 clear = ThemeManager::ClearColor();
        glClearColor(clear.x, clear.y, clear.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    HardwareOutput::SetEnabled(false);
    Handover::SetGuiHasLighting(false);
    if (screenTexture) glDeleteTextures(1, &screenTexture);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
