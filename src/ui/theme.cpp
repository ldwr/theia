#include "ui/theme.hpp"

namespace theia::ui {
namespace {

constexpr std::uint32_t kPanel = 0x25282E;
constexpr std::uint32_t kControl = 0x343941;
constexpr std::uint32_t kControlHovered = 0x414751;
constexpr std::uint32_t kAccent = 0x3E7F60;
constexpr std::uint32_t kAccentHovered = 0x4A9472;
constexpr std::uint32_t kText = 0xE6E7E9;
constexpr std::uint32_t kTextDim = 0x969BA3;

constexpr float kFontSize = 16.0F;

} // namespace

void applyTheme(ImGuiStyle& style) {
    ImGui::StyleColorsDark(&style);
    const auto set = [&style](ImGuiCol which, std::uint32_t rgb, float opacity = 1.0F) {
        style.Colors[which] = ImGui::ColorConvertU32ToFloat4(color(rgb, opacity));
    };
    set(ImGuiCol_Text, kText);
    set(ImGuiCol_TextDisabled, kTextDim);
    set(ImGuiCol_WindowBg, theme::kBackground);
    set(ImGuiCol_ChildBg, kPanel);
    set(ImGuiCol_PopupBg, kPanel);
    set(ImGuiCol_Border, kControl);
    set(ImGuiCol_TitleBg, kPanel);
    set(ImGuiCol_TitleBgActive, kPanel);
    set(ImGuiCol_FrameBg, kControl);
    set(ImGuiCol_FrameBgHovered, kControlHovered);
    set(ImGuiCol_FrameBgActive, kControlHovered);
    set(ImGuiCol_Button, kControl);
    set(ImGuiCol_ButtonHovered, kControlHovered);
    set(ImGuiCol_ButtonActive, kAccent);
    set(ImGuiCol_Header, kAccent);
    set(ImGuiCol_HeaderHovered, kControlHovered);
    set(ImGuiCol_HeaderActive, kAccentHovered);
    set(ImGuiCol_CheckMark, kAccentHovered);
    set(ImGuiCol_ScrollbarBg, kPanel, 0.0F);
    set(ImGuiCol_ScrollbarGrab, kControl);
    set(ImGuiCol_ScrollbarGrabHovered, kControlHovered);
    set(ImGuiCol_ScrollbarGrabActive, kControlHovered);
    set(ImGuiCol_ModalWindowDimBg, 0x101114, 0.6F);

    style.FontSizeBase = kFontSize;
    style.WindowPadding = {16.0F, 16.0F};
    style.FramePadding = {10.0F, 6.0F};
    style.ItemSpacing = {8.0F, 8.0F};
    style.ScrollbarSize = 10.0F;
    style.WindowBorderSize = 0.0F;
    style.ChildBorderSize = 0.0F;
    style.PopupBorderSize = 1.0F;
    style.ChildRounding = 8.0F;
    style.PopupRounding = 10.0F;
    style.WindowRounding = 10.0F;
    style.FrameRounding = 6.0F;
    style.ScrollbarRounding = 5.0F;
    style.WindowTitleAlign = {0.5F, 0.5F};
}

} // namespace theia::ui
