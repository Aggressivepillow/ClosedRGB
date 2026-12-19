#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#include <stdio.h>

#include "DeviceManager.h"
#include "Color.h"
#include "Logger.h"

static void glfw_error_callback(int error, const char* description) {
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// Apply dark grey + lilac theme
static void ApplyTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // Dark grey base
    colors[ImGuiCol_WindowBg]           = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);
    colors[ImGuiCol_ChildBg]            = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
    colors[ImGuiCol_PopupBg]            = ImVec4(0.14f, 0.14f, 0.16f, 1.00f);
    colors[ImGuiCol_Border]             = ImVec4(0.25f, 0.25f, 0.28f, 1.00f);
    colors[ImGuiCol_FrameBg]            = ImVec4(0.18f, 0.18f, 0.20f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]     = ImVec4(0.22f, 0.22f, 0.25f, 1.00f);
    colors[ImGuiCol_FrameBgActive]      = ImVec4(0.25f, 0.25f, 0.28f, 1.00f);
    colors[ImGuiCol_TitleBg]            = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
    colors[ImGuiCol_TitleBgActive]      = ImVec4(0.14f, 0.14f, 0.16f, 1.00f);
    colors[ImGuiCol_MenuBarBg]          = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);

    // Lilac accents
    const ImVec4 lilac      = ImVec4(0.72f, 0.55f, 0.85f, 1.00f);
    const ImVec4 lilacHover = ImVec4(0.80f, 0.65f, 0.92f, 1.00f);
    const ImVec4 lilacActive= ImVec4(0.65f, 0.48f, 0.78f, 1.00f);

    colors[ImGuiCol_Button]             = lilac;
    colors[ImGuiCol_ButtonHovered]      = lilacHover;
    colors[ImGuiCol_ButtonActive]       = lilacActive;
    colors[ImGuiCol_Header]             = ImVec4(0.72f, 0.55f, 0.85f, 0.40f);
    colors[ImGuiCol_HeaderHovered]      = ImVec4(0.72f, 0.55f, 0.85f, 0.60f);
    colors[ImGuiCol_HeaderActive]       = ImVec4(0.72f, 0.55f, 0.85f, 0.80f);
    colors[ImGuiCol_SliderGrab]         = lilac;
    colors[ImGuiCol_SliderGrabActive]   = lilacActive;
    colors[ImGuiCol_CheckMark]          = lilac;
    colors[ImGuiCol_Text]               = ImVec4(0.92f, 0.92f, 0.94f, 1.00f);

    style.WindowRounding = 6.0f;
    style.FrameRounding  = 4.0f;
    style.GrabRounding   = 4.0f;
}

int main(int, char**) {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return 1;

    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(900, 600, "ClosedRGB", nullptr, nullptr);
    if (!window) return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ApplyTheme();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    DeviceManager manager;
    manager.DetectDevices();

    float color[3] = {0.72f, 0.55f, 0.85f}; // default lilac

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("ClosedRGB", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);

        ImGui::Text("ClosedRGB");
        ImGui::Separator();

        if (ImGui::Button("Detect Devices")) {
            manager.DetectDevices();
        }
        ImGui::SameLine();
        if (ImGui::Button("List in Console")) {
            manager.ListDevices();
        }

        ImGui::Spacing();
        ImGui::Text("Devices:");
        // TODO: Draw actual device list once we have real controllers

        ImGui::Spacing();
        ImGui::Text("Color");
        if (ImGui::ColorEdit3("##color", color)) {
            manager.SetAllColor(
                static_cast<uint8_t>(color[0] * 255),
                static_cast<uint8_t>(color[1] * 255),
                static_cast<uint8_t>(color[2] * 255));
        }

        ImGui::End();

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.10f, 0.10f, 0.12f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
