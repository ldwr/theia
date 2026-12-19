#include "app/file_dialog.hpp"

// clang-format off
#include <windows.h>
#include <commdlg.h> // Needs windows.h before it.
// clang-format on

#include <algorithm>
#include <array>
#include <cstddef>

namespace theia::app {
namespace {

constexpr std::size_t kMaxPath = 4096;

/// Runs one of the two system dialogs.
std::optional<std::filesystem::path> ask(decltype(&GetOpenFileNameW) showDialog, DWORD flags,
                                         std::wstring_view name) {
    std::array<wchar_t, kMaxPath> file{};
    std::ranges::copy(name.substr(0, kMaxPath - 1), file.begin());

    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetActiveWindow();
    dialog.lpstrFilter = L"Chess games (*.pgn)\0*.pgn\0All files\0*.*\0";
    dialog.lpstrDefExt = L"pgn";
    dialog.lpstrFile = file.data();
    dialog.nMaxFile = static_cast<DWORD>(file.size());
    dialog.Flags = flags | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (showDialog(&dialog) == FALSE) {
        return std::nullopt;
    }
    return std::filesystem::path{file.data()};
}

} // namespace

std::optional<std::filesystem::path> askForPgnToOpen() {
    return ask(GetOpenFileNameW, OFN_FILEMUSTEXIST, {});
}

std::optional<std::filesystem::path> askWhereToSavePgn(std::wstring_view name) {
    return ask(GetSaveFileNameW, OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST, name);
}

} // namespace theia::app
