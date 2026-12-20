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

// UI size (owner: "make everything bigger"). Saved in gui.txt as "scale=1.5".
static float LoadUiScale() {
    std::ifstream in(Config::ResolveForRead("gui.txt"));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("scale=", 0) == 0) {
            const float v = std::strtof(line.c_str() + 6, nullptr);
            if (v >= 0.75f && v <= 3.0f) return v;
        }
    }
    return 2.0f;  // owner: "scale way up"
}

static void SaveUiScale(float scale) {
    std::ofstream out(Config::PathFor("gui.txt"));
    out << "scale=" << scale << "\n";
}

// Font and spacing for `scale` (1.0 = 16 px text). Uses the system's UI font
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
    ImFont* font = nullptr;
    for (const char* path : candidates) {
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) {
            font = io.Fonts->AddFontFromFileTTF(path, px);
            if (font) break;
        }
    }
    if (!font) {
        ImFontConfig cfg;
        cfg.SizePixels = px;
        io.Fonts->AddFontDefault(&cfg);
    }
    ImGui::GetStyle() = ImGuiStyle();
    ThemeManager::ApplyToImGui();
    ImGui::GetStyle().ScaleAllSizes(scale);
    if (rebuildTexture) {
        ImGui_ImplOpenGL3_DestroyFontsTexture();
        ImGui_ImplOpenGL3_CreateFontsTexture();
    }
}

int main(int, char**) {
    Platform::Initialize();
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return 1;

    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    float uiScale = LoadUiScale();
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

    ThemeManager::ApplyToImGui();
    TrayManager::Init();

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

    SyncManager sync;
    StubAudioSource audioStub;
    AudioReactiveEffect audioEffect;
    audioEffect.SetSource(&audioStub);
    StatColorMapper statMapper;

    std::string lastProfile = Config::GetLastProfile();
    if (!lastProfile.empty()) {
        manager.LoadAndApplyProfile(Config::ProfilePath(lastProfile, true));
    }

    float globalColor[3] = {0.72f, 0.55f, 0.85f};
    int selected = -1;
    std::set<int> multiSelected;
    bool applyToSelectedOnly = false;
    bool autoUpdateEffects = true;
    bool loadLastOnStartup = !lastProfile.empty();
    bool darkTheme = true;
    bool useAudioReactive = false;
    bool useStatMapping = false;
    double lastAudioUpdate = 0.0;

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

    bool showLog = false;

    HotkeyManager::Register("F1", [&]() { showLog = !showLog; });

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (pendingScale > 0.0f) {
            uiScale = pendingScale;
            pendingScale = 0.0f;
            ApplyUiScale(uiScale, true);
            SaveUiScale(uiScale);
        }

        if (ImGui::IsKeyPressed(ImGuiKey_F1)) {
            HotkeyManager::Process("F1");
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("ClosedRGB", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);

        ImGui::Text("ClosedRGB");
        ImGui::SameLine();
        if (ImGui::Button("Rescan")) {
            manager.DetectDevices();
            leaveScreenToStartupCopy();
            selected = -1;
            multiSelected.clear();
        }
        ImGui::SameLine();
        if (ImGui::Button(darkTheme ? "Light Theme" : "Dark Theme")) {
            darkTheme = !darkTheme;
            ThemeManager::SetTheme(darkTheme ? Theme::Dark : Theme::Light);
        }
        ImGui::SameLine();
        if (ImGui::Button("Minimize to Tray")) {
            TrayManager::MinimizeToTray();
        }
        ImGui::SameLine();
        if (ImGui::Button(showLog ? "Hide Log" : "Show Log")) {
            showLog = !showLog;
        }
        ImGui::SameLine();
        {
            static const float kSizes[] = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.25f, 2.5f, 3.0f};
            char label[16];
            std::snprintf(label, sizeof(label), "%d%%", static_cast<int>(uiScale * 100 + 0.5f));
            ImGui::SetNextItemWidth(110 * uiScale);
            if (ImGui::BeginCombo("UI size", label)) {
                for (float v : kSizes) {
                    char item[16];
                    std::snprintf(item, sizeof(item), "%d%%", static_cast<int>(v * 100 + 0.5f));
                    if (ImGui::Selectable(item, v == uiScale)) pendingScale = v;
                }
                ImGui::EndCombo();
            }
        }
        if (!statusLine.empty()) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", statusLine.c_str());
        }
        ImGui::Separator();

        ImGui::BeginChild("devices", ImVec2(460 * uiScale, 0), true);
        ImGui::Text("All Devices");
        ImGui::Checkbox("Apply to selected only", &applyToSelectedOnly);

        if (ImGui::ColorEdit3("##global", globalColor)) {
            if (!applyToSelectedOnly || multiSelected.empty()) {
                manager.SetAllColor(
                    static_cast<uint8_t>(globalColor[0] * 255),
                    static_cast<uint8_t>(globalColor[1] * 255),
                    static_cast<uint8_t>(globalColor[2] * 255));
            }
        }

        ImGui::Spacing();
        ImGui::Text("Global Effect");
        if (ImGui::BeginCombo("##globaleffect", effects[globalEffect].name.c_str())) {
            for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
                bool isSelected = (globalEffect == i);
                if (ImGui::Selectable(effects[i].name.c_str(), isSelected)) {
                    globalEffect = i;
                    Effect e = effects[i];
                    e.brightness = globalBrightness;
                    e.hue = globalHue;
                    e.saturation = globalSaturation;
                    e.speed = globalSpeed;
                    e.reverse = globalReverse;
                    manager.SetAllEffect(e);
                }
                if (isSelected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (ImGui::SliderFloat("Brightness", &globalBrightness, 0.0f, 1.0f)) {
            manager.SetAllBrightness(globalBrightness);
        }
        if (ImGui::SliderFloat("Hue", &globalHue, 0.0f, 1.0f)) {
            manager.SetAllHue(globalHue);
        }
        if (ImGui::SliderFloat("Saturation", &globalSaturation, 0.0f, 1.0f)) {
            manager.SetAllSaturation(globalSaturation);
        }
        if (ImGui::SliderFloat("Speed", &globalSpeed, 0.1f, 5.0f)) {
            Effect e = effects[globalEffect];
            e.brightness = globalBrightness;
            e.hue = globalHue;
            e.saturation = globalSaturation;
            e.speed = globalSpeed;
            e.reverse = globalReverse;
            manager.SetAllEffect(e);
        }
        if (ImGui::Checkbox("Reverse", &globalReverse)) {
            manager.SetAllReverse(globalReverse);
        }
        ImGui::Checkbox("Auto-update effects", &autoUpdateEffects);
        bool liveOutput = HardwareOutput::Enabled();
        if (ImGui::Checkbox("Send to hardware", &liveOutput)) {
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
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Off: preview only; ClosedRGB's startup copy keeps your lights.\n"
                              "On: the GUI drives the Commander (pump) and motherboard lighting live;\n"
                              "the startup copy pauses them and takes over again when you untick this.\n"
                              "RAM and the Ryujin screen always stay with the startup copy.");
        }
        if (ImGui::Button("Save as startup lighting")) {
            const bool ok = manager.SaveProfile(Config::ProfilePath("Startup", false), "Startup");
            statusLine = ok ? "Saved: ClosedRGB's startup copy applies it within a few seconds."
                            : "Could not save the startup lighting.";
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Make the current colours and effects what ClosedRGB shows at every login\n"
                              "(including the RAM). The running startup copy picks it up right away.");
        }

        ImGui::Spacing();
        ImGui::Text("Sync & Reactive");
        ImGui::Checkbox("Audio Reactive", &useAudioReactive);
        ImGui::Checkbox("Stat Color Mapping", &useStatMapping);

        ImGui::InputText("Group Name", syncGroupName, sizeof(syncGroupName));
        if (ImGui::Button("Add Sync Group")) {
            SyncGroup g;
            g.name = syncGroupName;
            for (int idx : multiSelected) g.deviceIndices.insert(idx);
            sync.AddGroup(g);
        }

        if (selected >= 0) {
            ImGui::Combo("Position", &positionIndex, positions, 7);
            if (ImGui::Button("Set Position")) {
                DevicePosition pos = static_cast<DevicePosition>(positionIndex);
                sync.SetPosition(selected, pos, 0.5f, 0.5f);
            }
        }

        ImGui::Spacing();
        ImGui::Text("Effect Preset");
        ImGui::InputText("##epname", effectPresetName, sizeof(effectPresetName));
        if (ImGui::Button("Save Effect Preset")) {
            EffectPreset p;
            p.name = effectPresetName;
            p.effect = effects[globalEffect];
            p.effect.brightness = globalBrightness;
            p.effect.hue = globalHue;
            p.effect.saturation = globalSaturation;
            p.effect.speed = globalSpeed;
            p.effect.reverse = globalReverse;
            PresetManager::SaveEffectPreset(PresetManager::EffectPresetPath(effectPresetName), p);
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Effect Preset")) {
            EffectPreset p;
            if (PresetManager::LoadEffectPreset(PresetManager::EffectPresetPath(effectPresetName), p)) {
                manager.SetAllEffect(p.effect);
            }
        }

        ImGui::Spacing();
        ImGui::Text("Profile");
        ImGui::InputText("Name", profileName, sizeof(profileName));
        if (ImGui::Button("Save Profile")) {
            if (manager.SaveProfile(Config::ProfilePath(profileName, false), profileName)) {
                Config::SetLastProfile(profileName);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Profile")) {
            if (manager.LoadAndApplyProfile(Config::ProfilePath(profileName, true))) {
                Config::SetLastProfile(profileName);
            }
        }
        ImGui::Checkbox("Load last profile on startup", &loadLastOnStartup);

        ImGui::Spacing();
        if (ImGui::Button("Export Config")) {
            Config::ExportAll("closedrgb_export.cfg");
        }
        ImGui::SameLine();
        if (ImGui::Button("Import Config")) {
            if (Config::ImportAll("closedrgb_export.cfg")) {
                manager.LoadDefaults();
                manager.ApplyDefaults();
            }
        }

        ImGui::Spacing();
        ImGui::Text("Devices");

        const auto& devices = manager.GetDevices();
        for (size_t i = 0; i < devices.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            bool isMulti = multiSelected.count(static_cast<int>(i)) > 0;
            if (ImGui::Checkbox("##ms", &isMulti)) {
                if (isMulti) multiSelected.insert(static_cast<int>(i));
                else multiSelected.erase(static_cast<int>(i));
            }
            ImGui::SameLine();
            bool isSelected = (selected == static_cast<int>(i));
            if (ImGui::Selectable(devices[i]->GetName().c_str(), isSelected)) {
                selected = static_cast<int>(i);
            }
            ImGui::SameLine();
            ImGui::TextDisabled("(%s)", devices[i]->GetType().c_str());
            ImGui::PopID();
        }

        if (selected >= 0 && selected < static_cast<int>(devices.size())) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Text("Selected: %s", devices[selected]->GetName().c_str());

            if (auto* mb = dynamic_cast<GigabyteIT5711*>(devices[selected].get())) {
                auto st = mb->GetStatus();
                if (mb->IsSimulated()) {
                    ImGui::TextDisabled("Simulated (built without hidapi)");
                } else if (!st.live) {
                    ImGui::TextDisabled("%s", HardwareOutput::Enabled() ? "Waiting for a colour..."
                                                                  : "Not live (turn on \"Send to hardware\")");
                } else {
                    ImGui::Text("Live, %s firmware %s", st.productName.c_str(), st.firmware.c_str());
                }
                ImGui::TextDisabled("%s", "ARGB headers, I/O cover and chipset. The 12 V RGB header is left alone.");
                if (!st.lastError.empty()) ImGui::TextDisabled("Last error: %s", st.lastError.c_str());
            }
            if (auto* corsair = dynamic_cast<CorsairCommanderCoreXT*>(devices[selected].get())) {
                auto st = corsair->GetStatus();
                if (corsair->IsSimulated()) {
                    ImGui::TextDisabled("Simulated (built without hidapi)");
                } else if (st.safetyTripped) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "Safety stop: a fan stopped. Device is back in hardware mode.");
                } else if (!st.live) {
                    ImGui::TextDisabled("%s", HardwareOutput::Enabled() ? "Connecting..."
                                                                  : "Not live (turn on \"Send to hardware\")");
                } else {
                    ImGui::Text("Live, firmware %s", st.firmware.c_str());
                }
                for (size_t i = 0; i < st.fanRpm.size(); ++i) {
                    bool conn = i < st.fanConnected.size() ? st.fanConnected[i] : true;
                    if (conn) ImGui::Text("Fan %d: %d RPM", static_cast<int>(i + 1), st.fanRpm[i]);
                }
                for (size_t i = 0; i < st.probeTempsC.size(); ++i) {
                    if (st.probeTempsC[i] == st.probeTempsC[i]) {  // not NaN
                        ImGui::Text("Probe %d: %.1f C", static_cast<int>(i + 1), st.probeTempsC[i]);
                    }
                }
                if (!st.lastError.empty()) ImGui::TextDisabled("Last error: %s", st.lastError.c_str());
                if (st.live) {
                    ImGui::TextDisabled("%s", st.fansAtMax ? "All fan ports: fixed 100% (saved on device)"
                                                     : "Fan ports: not confirmed at 100%");
                }
            }

            static float deviceColor[3] = {0.72f, 0.55f, 0.85f};
            if (ImGui::ColorEdit3("##device", deviceColor)) {
                manager.SetColor(selected,
                    static_cast<uint8_t>(deviceColor[0] * 255),
                    static_cast<uint8_t>(deviceColor[1] * 255),
                    static_cast<uint8_t>(deviceColor[2] * 255));
            }

            Effect current = manager.GetEffect(selected);
            int deviceEffectIdx = 0;
            for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
                if (effects[i].name == current.name) {
                    deviceEffectIdx = i;
                    break;
                }
            }

            ImGui::Text("Device Effect");
            if (ImGui::BeginCombo("##deviceeffect", effects[deviceEffectIdx].name.c_str())) {
                for (int i = 0; i < static_cast<int>(effects.size()); ++i) {
                    bool isSelected = (deviceEffectIdx == i);
                    if (ImGui::Selectable(effects[i].name.c_str(), isSelected)) {
                        Effect e = effects[i];
                        e.brightness = current.brightness;
                        e.hue = current.hue;
                        e.saturation = current.saturation;
                        e.speed = current.speed;
                        e.reverse = current.reverse;
                        manager.SetEffect(selected, e);
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            float devBright = current.brightness;
            if (ImGui::SliderFloat("Dev Brightness", &devBright, 0.0f, 1.0f)) {
                manager.SetBrightness(selected, devBright);
            }
            float devHue = current.hue;
            if (ImGui::SliderFloat("Dev Hue", &devHue, 0.0f, 1.0f)) {
                manager.SetHue(selected, devHue);
            }
            float devSat = current.saturation;
            if (ImGui::SliderFloat("Dev Saturation", &devSat, 0.0f, 1.0f)) {
                manager.SetSaturation(selected, devSat);
            }
            bool devRev = current.reverse;
            if (ImGui::Checkbox("Dev Reverse", &devRev)) {
                manager.SetReverse(selected, devRev);
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("preview", ImVec2(0, 0), true);
        ImGui::Text("Ryujin Screen");
        {
            const char* modes[] = {"Off (leave it to other programs)", "Text page", "ClosedRGB live screen"};
            ImGui::SetNextItemWidth(300 * uiScale);
            if (ImGui::Combo("On the cooler", &screenModeIndex, modes, 3)) {
                const auto m = static_cast<RyujinLCDController::ScreenMode>(screenModeIndex);
                statusLine = RyujinLCDController::SaveScreenMode(m)
                                 ? "Ryujin setting saved: the startup copy switches within a few seconds."
                                 : "Could not save the Ryujin setting.";
            }
        }
        static double lastLivePreview = -10.0;
        if (glfwGetTime() - lastLivePreview > 1.0) {
            lastLivePreview = glfwGetTime();
            const HostReadings host = hostSensors->Read();
            const std::time_t t = std::time(nullptr);
            std::tm local{};
#ifdef _WIN32
            localtime_s(&local, &t);
#else
            localtime_r(&t, &local);
#endif
            UpdateScreenTexture(StatsScreen(host, local).Rgb());
        }
        if (screenTexture != 0) {
            ImGui::Image((ImTextureID)(intptr_t)screenTexture,
                         ImVec2(ScreenRenderer::Width * uiScale, ScreenRenderer::Height * uiScale));
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("Preview. The CPU temperature needs Administrator rights, so it may show -- here; "
                               "the cooler itself shows it.");
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Older screen layouts (software preview only, not sent to the cooler)")) {

        if (ImGui::BeginCombo("Layout", ScreenLayoutManager::GetName(layouts[currentLayout]).c_str())) {
            for (int i = 0; i < static_cast<int>(layouts.size()); ++i) {
                bool isSelected = (currentLayout == i);
                if (ImGui::Selectable(ScreenLayoutManager::GetName(layouts[i]).c_str(), isSelected)) {
                    currentLayout = i;
                    for (const auto& d : devices) {
                        if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                            lcd->SetLayout(layouts[i]);
                        }
                    }
                }
                if (isSelected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (layouts[currentLayout] == ScreenLayout::ROGGrid) {
            if (ImGui::BeginCombo("ROG Variant", ScreenLayoutManager::GetROGVariantName(rogVariants[currentROGVariant]).c_str())) {
                for (int i = 0; i < static_cast<int>(rogVariants.size()); ++i) {
                    bool isSelected = (currentROGVariant == i);
                    if (ImGui::Selectable(ScreenLayoutManager::GetROGVariantName(rogVariants[i]).c_str(), isSelected)) {
                        currentROGVariant = i;
                        screenStyle.rogVariant = rogVariants[i];
                        for (const auto& d : devices) {
                            if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                                lcd->SetStyle(screenStyle);
                            }
                        }
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            if (ImGui::InputText("Logo Text", logoText, sizeof(logoText))) {
                screenStyle.logoText = logoText;
                for (const auto& d : devices) {
                    if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                        lcd->SetStyle(screenStyle);
                    }
                }
            }
        }

        if (layouts[currentLayout] == ScreenLayout::Gauges || layouts[currentLayout] == ScreenLayout::Dials) {
            if (ImGui::BeginCombo("Gauge Style", ScreenLayoutManager::GetGaugeName(gauges[currentGauge]).c_str())) {
                for (int i = 0; i < static_cast<int>(gauges.size()); ++i) {
                    bool isSelected = (currentGauge == i);
                    if (ImGui::Selectable(ScreenLayoutManager::GetGaugeName(gauges[i]).c_str(), isSelected)) {
                        currentGauge = i;
                        screenStyle.gauge = gauges[i];
                        for (const auto& d : devices) {
                            if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                                lcd->SetStyle(screenStyle);
                            }
                        }
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
        }

        if (ImGui::BeginCombo("Font", ScreenLayoutManager::GetFontName(fonts[currentFont]).c_str())) {
            for (int i = 0; i < static_cast<int>(fonts.size()); ++i) {
                bool isSelected = (currentFont == i);
                if (ImGui::Selectable(ScreenLayoutManager::GetFontName(fonts[i]).c_str(), isSelected)) {
                    currentFont = i;
                    screenStyle.font = fonts[i];
                    for (const auto& d : devices) {
                        if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                            lcd->SetStyle(screenStyle);
                        }
                    }
                }
                if (isSelected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (fonts[currentFont] == FontStyle::FreeFontMode) {
            if (ImGui::BeginCombo("Free Font", freeFonts[currentFreeFont].name.c_str())) {
                for (int i = 0; i < static_cast<int>(freeFonts.size()); ++i) {
                    bool isSelected = (currentFreeFont == i);
                    if (ImGui::Selectable(freeFonts[i].name.c_str(), isSelected)) {
                        currentFreeFont = i;
                        screenStyle.freeFont = freeFonts[i].id;
                        FontLoader::LoadFont(freeFonts[i].id);
                        for (const auto& d : devices) {
                            if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                                lcd->SetStyle(screenStyle);
                            }
                        }
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
        }

        if (ImGui::SliderFloat("Font Scale", &fontScale, 0.5f, 2.0f)) {
            screenStyle.fontScale = fontScale;
            for (const auto& d : devices) {
                if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                    lcd->SetStyle(screenStyle);
                }
            }
        }

        ImGui::Spacing();
        ImGui::Text("Screen Preset");
        ImGui::InputText("##spname", screenPresetName, sizeof(screenPresetName));
        if (ImGui::Button("Save Screen Preset")) {
            ScreenPreset sp;
            sp.name = screenPresetName;
            sp.layout = layouts[currentLayout];
            sp.style = screenStyle;
            sp.metrics = selectedMetrics;
            sp.customText = customText;
            PresetManager::SaveScreenPreset(PresetManager::ScreenPresetPath(screenPresetName), sp);
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Screen Preset")) {
            ScreenPreset sp;
            if (PresetManager::LoadScreenPreset(PresetManager::ScreenPresetPath(screenPresetName), sp)) {
                for (const auto& d : devices) {
                    if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                        lcd->SetLayout(sp.layout);
                        lcd->SetStyle(sp.style);
                        lcd->SetSelectedMetrics(sp.metrics);
                        lcd->SetCustomText(sp.customText);
                    }
                }
            }
        }

        if (layouts[currentLayout] == ScreenLayout::CustomText) {
            if (ImGui::InputText("Custom Text", customText, sizeof(customText))) {
                for (const auto& d : devices) {
                    if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                        lcd->SetCustomText(customText);
                    }
                }
            }
        }

        if (layouts[currentLayout] == ScreenLayout::CustomMix) {
            ImGui::Text("Metrics");
            bool changed = false;
            for (Metric m : allMetrics) {
                bool enabled = selectedMetrics.count(m) > 0;
                if (ImGui::Checkbox(ScreenLayoutManager::GetMetricName(m).c_str(), &enabled)) {
                    if (enabled) selectedMetrics.insert(m);
                    else selectedMetrics.erase(m);
                    changed = true;
                }
            }
            if (changed) {
                for (const auto& d : devices) {
                    if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                        lcd->SetSelectedMetrics(selectedMetrics);
                    }
                }
            }
        }

        }  // older layouts

        double now = glfwGetTime();

        if (useAudioReactive && (now - lastAudioUpdate) > 0.05) {
            Color c = audioEffect.Update(0.05f);
            manager.SetAllColor(c.r, c.g, c.b);
            lastAudioUpdate = now;
        }

        if (useStatMapping) {
            SystemStats dummy;
            dummy.cpuTempC = 59.0f;
            dummy.gpuClockMHz = 3103.0f;
            dummy.ramClockMHz = 3000.0f;
            dummy.cpuClockMHz = 5425.0f;
            dummy.fps = 165.0f;
            Color c = statMapper.Map(dummy);
            manager.SetAllColor(c.r, c.g, c.b);
        }

        if (autoUpdateEffects) {
            manager.UpdateEffects();
        }

        sync.Advance(0.016f);

        if (showLog) {
            ImGui::Separator();
            ImGui::Text("Log");
            auto lines = LogBuffer::GetRecent(30);
            ImGui::BeginChild("logview", ImVec2(0, 150 * uiScale), true);
            for (const auto& line : lines) {
                ImGui::TextUnformatted(line.c_str());
            }
            ImGui::EndChild();
            if (ImGui::Button("Clear Log")) {
                LogBuffer::Clear();
            }
        }

        ImGui::EndChild();

        ImGui::End();

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(darkTheme ? 0.10f : 0.94f, darkTheme ? 0.10f : 0.94f, darkTheme ? 0.12f : 0.96f, 1.00f);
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
