#pragma once

#include <imgui.h>

#include <cstdint>

namespace theia::ui {

/// An ImGui colour from 0xRRGGBB and an opacity.
[[nodiscard]] constexpr ImU32 color(std::uint32_t rgb, float opacity = 1.0F) noexcept {
    const std::uint32_t red = rgb >> 16U;
    const std::uint32_t green = (rgb >> 8U) & 0xFFU;
    const std::uint32_t blue = rgb & 0xFFU;
    const auto alpha = static_cast<std::uint32_t>(opacity * 255.0F);
    return red | (green << 8U) | (blue << 16U) | (alpha << 24U);
}

/// The colours of the board and of text with a meaning. Everything else uses the ImGui style.
namespace theme {

inline constexpr std::uint32_t kBackground = 0x1B1D21;

inline constexpr ImU32 kLightSquare = color(0xE8E4D9);
inline constexpr ImU32 kDarkSquare = color(0x6F8CA3);
inline constexpr ImU32 kLastMove = color(0xE3C34D, 0.50F);
inline constexpr ImU32 kSelected = color(0x3E9B6E, 0.65F);
inline constexpr ImU32 kDropTarget = color(0x3E9B6E, 0.45F);
inline constexpr ImU32 kCheck = color(0xD9382C, 0.65F);
inline constexpr ImU32 kMarked = color(0xD9662C, 0.65F);
inline constexpr ImU32 kTarget = color(0x1E4A36, 0.45F);
inline constexpr ImU32 kArrow = color(0xE08A2E, 0.85F);
inline constexpr ImU32 kShade = color(0x101114, 0.55F);
inline constexpr ImU32 kPickerSquare = color(0xF4F2EC);
inline constexpr ImU32 kPickerHovered = color(0xE3C34D);

inline constexpr ImU32 kError = color(0xF08A7E);
inline constexpr ImU32 kAccentText = color(0x8CC9A9);

} // namespace theme

/// Gives `style` Theia's colours and spacing, at 100 % display scaling.
void applyTheme(ImGuiStyle& style);

} // namespace theia::ui
