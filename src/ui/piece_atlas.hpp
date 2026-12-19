#pragma once

#include "core/types.hpp"
#include "ui/texture.hpp"

#include <imgui.h>

#include <array>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>

struct NSVGimage;

namespace theia::ui {

/// The outlines of the twelve pieces, read from SVG files.
class PieceArt {
public:
    /// Reads wK.svg, bP.svg and so on from `folder`.
    [[nodiscard]] static std::expected<PieceArt, std::string>
    load(const std::filesystem::path& folder);

    [[nodiscard]] NSVGimage& image(core::Piece piece) const noexcept {
        return *images_[core::toIndex(piece)];
    }

private:
    struct ImageDeleter {
        void operator()(NSVGimage* image) const noexcept;
    };

    PieceArt() = default;

    std::array<std::unique_ptr<NSVGimage, ImageDeleter>, core::kPieceCount> images_;
};

/// The twelve pieces as pixels in one texture, rasterised for one size so they are always sharp.
class PieceAtlas {
public:
    /// Rasterises the pieces `size` pixels wide and high, unless they already are.
    void fit(const PieceArt& art, int size);

    /// Draws `piece` with its top left corner at `position`.
    void draw(ImDrawList& list, core::Piece piece, ImVec2 position, float opacity = 1.0F) const;

    [[nodiscard]] int size() const noexcept { return size_; }

private:
    Texture texture_;
    int size_ = 0;
};

} // namespace theia::ui
