// Build tool: writes the C# component bindings (GenerateCSharpComponents) to the path it's given.
// The file is only rewritten when it changes, so an unchanged registry doesn't rebuild the C#.
#include <cstdio>
#include <fstream>
#include <sstream>

#include "Core/CSharpBindings.h"
#include "Core/ComponentRegistry.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: GenerateBindings <output.cs>\n");
        return 1;
    }
    const std::string source = Elysium::GenerateCSharpComponents(Elysium::ComponentRegistry::Instance());

    std::ifstream existing(argv[1], std::ios::binary);
    std::stringstream current;
    current << existing.rdbuf();
    if (existing && current.str() == source) return 0;
    existing.close();

    std::ofstream out(argv[1], std::ios::binary);
    out << source;
    return out ? 0 : 1;
}
