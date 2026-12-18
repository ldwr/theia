#include "ui/window.hpp"

#include <imgui.h>
#include <windows.h>

#include <cstdio>
#include <string>

namespace {

using theia::ui::NextFrame;

/// Optimised builds have no console, so a fatal error also gets a message box.
void reportFatalError(const std::string& message) {
    std::fprintf(stderr, "theia: %s\n", message.c_str());
    MessageBoxA(nullptr, message.c_str(), "Theia", MB_OK | MB_ICONERROR);
}

/// Stands in for the menu screen until it exists.
NextFrame drawPlaceholder() {
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.WorkPos);
    ImGui::SetNextWindowSize(viewport.WorkSize);

    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoBringToFrontOnFocus;
    if (ImGui::Begin("##placeholder", nullptr, kFlags)) {
        ImGui::TextUnformatted("Theia");
        ImGui::TextDisabled("Dear ImGui %s", IMGUI_VERSION);
    }
    ImGui::End();
    return NextFrame::OnEvent;
}

} // namespace

int main() {
    auto window = theia::ui::Window::create({.title = "Theia", .width = 1280, .height = 800});
    if (!window) {
        reportFatalError(window.error());
        return 1;
    }
    window->run(drawPlaceholder);
    return 0;
}
