#include "ui/piece_atlas.hpp"

#include "ui/theme.hpp"

#include <nanosvg.h>
#include <nanosvgrast.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <string_view>
#include <vector>

namespace theia::ui {
namespace {

// The atlas has a row for each colour and a column for each type of piece.
constexpr int kColumns = static_cast<int>(core::kPieceTypeCount);
constexpr int kRows = static_cast<int>(core::kColorCount);

constexpr int columnOf(core::Piece piece) noexcept {
    return static_cast<int>(core::toIndex(core::typeOf(piece)));
}

constexpr int rowOf(core::Piece piece) noexcept {
    return static_cast<int>(core::toIndex(core::colorOf(piece)));
}

std::string fileName(core::Piece piece) {
    constexpr std::string_view kLetters = "PNBRQK";
    return std::format("{}{}.svg", core::colorOf(piece) == core::Color::White ? 'w' : 'b',
                       kLetters[core::toIndex(core::typeOf(piece))]);
}

struct RasterizerDeleter {
    void operator()(NSVGrasterizer* rasterizer) const noexcept { nsvgDeleteRasterizer(rasterizer); }
};

} // namespace

void PieceArt::ImageDeleter::operator()(NSVGimage* image) const noexcept {
    nsvgDelete(image);
}

std::expected<PieceArt, std::string> PieceArt::load(const std::filesystem::path& folder) {
    PieceArt art;
    for (std::size_t i = 0; i < core::kPieceCount; ++i) {
        const std::string name = fileName(static_cast<core::Piece>(i));
        std::ifstream file{folder / name, std::ios::binary};
        std::string svg{std::istreambuf_iterator{file}, {}};
        art.images_[i].reset(nsvgParse(svg.data(), "px", 96.0F));
        if (!art.images_[i] || art.images_[i]->shapes == nullptr) {
            return std::unexpected(std::format("Cannot load the piece {}.", name));
        }
    }
    return art;
}

void PieceAtlas::fit(const PieceArt& art, int size) {
    if (size == size_) {
        return;
    }
    size_ = size;
    const int width = kColumns * size;
    const int height = kRows * size;
    const int stride = width * 4;
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(stride) *
                                   static_cast<std::size_t>(height));
    const std::unique_ptr<NSVGrasterizer, RasterizerDeleter> rasterizer{nsvgCreateRasterizer()};
    for (std::size_t i = 0; i < core::kPieceCount; ++i) {
        const auto piece = static_cast<core::Piece>(i);
        NSVGimage& image = art.image(piece);
        std::uint8_t* cell = rgba.data() +
                             static_cast<std::ptrdiff_t>(rowOf(piece) * size) * stride +
                             static_cast<std::ptrdiff_t>(columnOf(piece) * size) * 4;
        nsvgRasterize(rasterizer.get(), &image, 0.0F, 0.0F, static_cast<float>(size) / image.width,
                      cell, size, size, stride);
    }
    texture_ = Texture{width, height, rgba};
}

void PieceAtlas::draw(ImDrawList& list, core::Piece piece, ImVec2 position, float opacity) const {
    constexpr ImVec2 kCell{1.0F / static_cast<float>(kColumns), 1.0F / static_cast<float>(kRows)};
    const ImVec2 uv{static_cast<float>(columnOf(piece)) * kCell.x,
                    static_cast<float>(rowOf(piece)) * kCell.y};
    const auto size = static_cast<float>(size_);
    list.AddImage(texture_.id(), position, position + ImVec2{size, size}, uv, uv + kCell,
                  color(0xFFFFFF, opacity));
}

} // namespace theia::ui
