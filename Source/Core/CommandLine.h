#pragma once

#include <optional>
#include <string>

namespace Elysium {

struct CommandLineArgs {
    std::string projectPath;  // empty: the pack beside the exe, else HelloWorld
    bool editor = false;
    // Set: write a pack or an export there and exit. Empty: in the default place.
    std::optional<std::string> packPath;
    std::optional<std::string> exportPath;
};

class CommandLine {
   public:
    static CommandLineArgs Parse(int argc, char** argv);
};

}  // namespace Elysium
