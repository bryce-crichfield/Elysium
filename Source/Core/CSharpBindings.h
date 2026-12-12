#pragma once

#include <string>

namespace Elysium {

class ComponentRegistry;

// The C# source (Elysium namespace) of a struct per reflected component: a view on an entity's
// component whose properties reach the C++ fields through the native host (Source/Dotnet).
// Numbers, vectors and colors are refs into the component; strings are copied across.
std::string GenerateCSharpComponents(const ComponentRegistry& registry);

}  // namespace Elysium
