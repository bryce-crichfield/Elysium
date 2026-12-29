#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Elysium {

// The OS's own file dialogs, one at a time. They run alongside the editor rather than blocking the frame,
// so the window keeps drawing while one is up.
class OsFileDialog {
   public:
    OsFileDialog();
    ~OsFileDialog();

    // `filters` pairs a label with its patterns: {"Project", "Project.xml"}.
    void OpenFile(const std::string& title, const std::string& startPath, const std::vector<std::string>& filters);
    void SaveFile(const std::string& title, const std::string& startPath, const std::vector<std::string>& filters);
    void SelectFolder(const std::string& title, const std::string& startPath);
    bool IsOpen() const { return pending_ != nullptr; }

    // The chosen path, on the frame the dialog closes with one; nothing while it's open or if cancelled.
    std::optional<std::string> Poll();

   private:
    struct Pending;
    std::unique_ptr<Pending> pending_;
};

}  // namespace Elysium
