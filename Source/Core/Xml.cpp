#include "Core/Xml.h"
#include <tinyxml2.h>
#include <cstdio>
#include <cstdlib>
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Math/Polygon.h"

namespace Elysium {

std::string ColorToHex(Color color) {
    char hex[10];  // '#' + 8 hex digits + null terminator
    snprintf(hex, sizeof(hex), "#%02X%02X%02X%02X", color.r, color.g, color.b, color.a);
    return std::string(hex);
}

std::string FloatText(float value) {
    char text[32];
    for (int precision = 6; precision <= 9; ++precision) {
        snprintf(text, sizeof(text), "%.*g", precision, value);
        if (std::strtof(text, nullptr) == value)
            break;
    }
    return text;
}

std::string ReadPolygonAttribute(tinyxml2::XMLElement* el, const char* name) {
    if (const char* points = el->Attribute(name)) return points;
    if (el->Attribute("diamondW") && el->Attribute("diamondH")) {
        return Polygon::IsoDiamond(el->FloatAttribute("diamondW"), el->FloatAttribute("diamondH")).Format();
    }
    return {};
}

Color ParseHexColor(const std::string& hex, Color defaultColor) {
    if (hex.empty() || hex[0] != '#')
        return defaultColor;

    std::string colorStr = hex.substr(1);  // Remove '#'

    if (colorStr.length() == 6) {
        // #RRGGBB format
        unsigned int colorValue = std::stoul(colorStr, nullptr, 16);
        return {
            (unsigned char)((colorValue >> 16) & 0xFF),  // R
            (unsigned char)((colorValue >> 8) & 0xFF),   // G
            (unsigned char)(colorValue & 0xFF),          // B
            255                                          // A (full opacity)
        };
    } else if (colorStr.length() == 8) {
        // #RRGGBBAA format
        unsigned int colorValue = std::stoul(colorStr, nullptr, 16);
        return {
            (unsigned char)((colorValue >> 24) & 0xFF),  // R
            (unsigned char)((colorValue >> 16) & 0xFF),  // G
            (unsigned char)((colorValue >> 8) & 0xFF),   // B
            (unsigned char)(colorValue & 0xFF)           // A
        };
    }

    return defaultColor;
}

bool LoadXml(const Path& path, tinyxml2::XMLDocument& doc) {
    auto text = ReadFile(path);
    if (!text || doc.Parse(text->data(), text->size()) != tinyxml2::XML_SUCCESS) {
        LOG_ERRORF("Xml", "Failed to load xml file: %s (%s)", path.c_str(), text ? doc.ErrorStr() : "not found");
        return false;
    }
    return true;
}

bool SaveXml(const std::string& filePath, tinyxml2::XMLDocument& doc) {
    tinyxml2::XMLError result = doc.SaveFile(filePath.c_str());
    if (result != tinyxml2::XML_SUCCESS) {
        LOG_ERRORF("Xml", "Failed to save xml file: %s", filePath.c_str());
        return false;
    } else {
        LOG_INFO("Xml", "XML file saved successfully");
    }
    return true;
}

}  // namespace Elysium
