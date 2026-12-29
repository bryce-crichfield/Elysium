#include "Editor/Widgets/OsFileDialog.h"

#include <variant>

// Kept to this file: on Windows it brings in <windows.h>, whose names collide with raylib's.
#include "portable-file-dialogs.h"

namespace Elysium {

namespace {

std::string ChosenPath(pfd::open_file& dialog) {
    const std::vector<std::string> files = dialog.result();
    return files.empty() ? std::string() : files.front();
}
std::string ChosenPath(pfd::save_file& dialog) {
    return dialog.result();
}
std::string ChosenPath(pfd::select_folder& dialog) {
    return dialog.result();
}

}  // namespace

struct OsFileDialog::Pending {
    // Built in place: a dialog's thread keeps a pointer to it.
    template <typename Dialog, typename... Args>
    explicit Pending(std::in_place_type_t<Dialog> type, const Args&... args) : dialog(type, args...) {}

    std::variant<pfd::open_file, pfd::save_file, pfd::select_folder> dialog;
};

OsFileDialog::OsFileDialog() = default;
OsFileDialog::~OsFileDialog() = default;

void OsFileDialog::OpenFile(const std::string& title, const std::string& startPath, const std::vector<std::string>& filters) {
    if (!pending_)
        pending_ = std::make_unique<Pending>(std::in_place_type<pfd::open_file>, title, startPath, filters);
}

void OsFileDialog::SaveFile(const std::string& title, const std::string& startPath, const std::vector<std::string>& filters) {
    if (!pending_)
        pending_ = std::make_unique<Pending>(std::in_place_type<pfd::save_file>, title, startPath, filters);
}

void OsFileDialog::SelectFolder(const std::string& title, const std::string& startPath) {
    if (!pending_)
        pending_ = std::make_unique<Pending>(std::in_place_type<pfd::select_folder>, title, startPath);
}

std::optional<std::string> OsFileDialog::Poll() {
    if (!pending_ || !std::visit([](auto& dialog) { return dialog.ready(0); }, pending_->dialog))
        return std::nullopt;
    std::string path = std::visit([](auto& dialog) { return ChosenPath(dialog); }, pending_->dialog);
    pending_.reset();
    if (path.empty())
        return std::nullopt;
    return path;
}

}  // namespace Elysium
