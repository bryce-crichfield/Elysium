#include "Core/CSharpBindings.h"

#include <cctype>
#include <set>
#include <sstream>

#include "Core/ComponentRegistry.h"

namespace Elysium {

namespace {

// "scaleX" -> "ScaleX", "World X" -> "WorldX".
std::string PascalCase(const std::string& text) {
    std::string out;
    bool upper = true;
    for (unsigned char c : text) {
        if (!std::isalnum(c)) {
            upper = true;
            continue;
        }
        out += upper ? static_cast<char>(std::toupper(c)) : static_cast<char>(c);
        upper = false;
    }
    if (!out.empty() && std::isdigit(static_cast<unsigned char>(out[0]))) out = "_" + out;
    return out;
}

bool IsIdentifier(const std::string& name) {
    if (name.empty() || std::isdigit(static_cast<unsigned char>(name[0]))) return false;
    for (unsigned char c : name) {
        if (!std::isalnum(c) && c != '_') return false;
    }
    return true;
}

// The value type a field is a ref to; empty for the string kinds, which are copied.
const char* RefType(FieldType type) {
    switch (type) {
        case FieldType::Bool: return "bool";
        case FieldType::Int:
        case FieldType::Choice: return "int";
        case FieldType::Float: return "float";
        case FieldType::Vector2: return "Vector2";
        case FieldType::Color: return "Color";
        case FieldType::String:
        case FieldType::Text:
        case FieldType::Asset: return "";
    }
    return "";
}

void WriteComponent(std::ostringstream& out, const std::string& registryName, const std::string& typeName,
                    const FieldList& fields) {
    out << "public readonly unsafe struct " << typeName << " : IComponent<" << typeName << ">\n{\n";
    out << "    static int id = -1;\n";
    out << "    public static int Id => id >= 0 ? id : id = Native.ComponentId(\"" << registryName << "\");\n";
    out << "    public static " << typeName << " From(Entity entity) => new(entity);\n";
    out << "    readonly Entity entity;\n";
    out << "    " << typeName << "(Entity entity) { this.entity = entity; }\n";

    std::set<std::string> used = {typeName, "Id", "From"};
    for (size_t i = 0; i < fields.size(); ++i) {
        const FieldInfo& field = fields[i];
        std::string name = PascalCase(field.key.empty() ? field.section + " " + field.label : field.key);
        if (name == typeName) name = "Value";
        if (name.empty() || used.count(name)) name += std::to_string(i);
        used.insert(name);

        const std::string address = "Native.Field(entity, Id, " + std::to_string(i) + ")";
        const std::string type = RefType(field.type);
        out << "\n";
        if (!type.empty()) {
            out << "    public ref " << (field.readOnly ? "readonly " : "") << type << " " << name << " => ref *("
                << type << "*)" << address << ";\n";
        } else if (field.readOnly) {
            out << "    public string " << name << " => Native.GetString(" << address << ");\n";
        } else {
            out << "    public string " << name << "\n    {\n";
            out << "        get => Native.GetString(" << address << ");\n";
            out << "        set => Native.SetString(" << address << ", value);\n";
            out << "    }\n";
        }
    }
    out << "}\n\n";
}

}  // namespace

std::string GenerateCSharpComponents(const ComponentRegistry& registry) {
    // Types the Elysium assembly already defines.
    static const std::set<std::string> taken = {"Script", "Entity", "Engine", "Host", "Native", "Color", "IComponent"};

    std::ostringstream out;
    out << "// Generated from the engine's component registry (Core/CSharpBindings.cpp). Don't edit.\n";
    out << "using System.Numerics;\n\nnamespace Elysium;\n\n";
    for (const auto& [name, type] : registry.GetComponentTypes()) {
        const FieldList* fields = registry.GetFields(name);
        if (!fields || fields->empty() || !IsIdentifier(name)) continue;
        WriteComponent(out, name, taken.count(name) ? name + "Component" : name, *fields);
    }
    return out.str();
}

}  // namespace Elysium
