#pragma once

#include <imgui.h>

#include <cstdint>
#include <span>

namespace theia::ui {

/// An OpenGL texture of RGBA pixels, for drawing at its exact size.
class Texture {
public:
    /// No texture.
    Texture() = default;
    /// Uploads `rgba`: four bytes per pixel, rows from top to bottom.
    Texture(int width, int height, std::span<const std::uint8_t> rgba);

    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;
    ~Texture();

    [[nodiscard]] ImTextureID id() const noexcept { return name_; }

private:
    unsigned name_ = 0;
};

} // namespace theia::ui
