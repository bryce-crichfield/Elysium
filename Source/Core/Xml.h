#pragma once

#include <tinyxml2.h>
#include <any>
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <variant>
#include <vector>
#include "Core/Graphics.h"
#include "Core/Path.h"
#include "Core/System.h"

using namespace tinyxml2;

namespace Elysium {

class XMLBuilder;  // forward declaration for XmlSavable concept

// Concept for components that can be loaded from XML. Every component takes a
// ServiceLocator& uniformly, even the majority that ignore it — one code path
// beats a two-signature concept for the handful that need IAssetService etc.
template<typename T>
concept XmlLoadable = requires(T& c, XMLElement* el, ServiceLocator& services) {
    { T::LoadXml(c, el, services) } -> std::same_as<void>;
};

// Concept for components that can be saved to XML
template<typename T>
concept XmlSavable = requires(const T& c, XMLBuilder& builder) {
    { T::SaveXml(c, builder) } -> std::same_as<void>;
};

std::string ColorToHex(Color color);

// The shortest text that reads back as `value`, so a hand-written 0.3967 stays 0.3967.
std::string FloatText(float value);

Color ParseHexColor(const std::string& hex, Color defaultColor = Colors::Blank);

// A polygon attribute ("x,y x,y ..."), or the diamondW/diamondH shorthand for an isometric
// diamond. Returns the point-list text, empty when neither is present.
std::string ReadPolygonAttribute(tinyxml2::XMLElement* el, const char* name);


template <typename Func>
void VisitElement(tinyxml2::XMLElement* parent, const char* xmlName, Func func) {
    if (tinyxml2::XMLElement* element = parent->FirstChildElement(xmlName)) {
        func(element);
    }
}

// Iterates through child elements with a specific tag name
template <typename Func>
void ForEachElement(tinyxml2::XMLElement* parent, const char* xmlName, Func func) {
    for (tinyxml2::XMLElement* element = parent->FirstChildElement(xmlName);
         element != nullptr;
         element = element->NextSiblingElement(xmlName)) {
        func(element);
    }
}

// Iterates through ALL child elements (regardless of tag name)
template <typename Func>
void ForEachChild(tinyxml2::XMLElement* parent, Func func) {
    for (tinyxml2::XMLElement* child = parent->FirstChildElement();
         child != nullptr;
         child = child->NextSiblingElement()) {
        func(child);
    }
}

// Parses a file read through ReadFile (the mounted project, or the engine's own files).
bool LoadXml(const Path& path, tinyxml2::XMLDocument& doc);

bool SaveXml(const std::string& filePath, tinyxml2::XMLDocument& doc);

class XMLBuilder {
   private:
    tinyxml2::XMLDocument* doc;
    tinyxml2::XMLElement* current;

   public:
    XMLBuilder(tinyxml2::XMLDocument* document, tinyxml2::XMLElement* parent) : doc(document), current(parent) {}

    XMLBuilder AddElement(const char* name) {
        tinyxml2::XMLElement* elem = doc->NewElement(name);
        current->InsertEndChild(elem);
        return XMLBuilder(doc, elem);
    }

    XMLBuilder& SetAttribute(const char* name, const auto& value) {
        current->SetAttribute(name, value);
        return *this;
    }

    XMLBuilder& SetText(const auto& text) {
        current->SetText(text);
        return *this;
    }

    tinyxml2::XMLElement* GetElement() const { return current; }

    XMLBuilder Parent() {
        return XMLBuilder(doc, current->Parent()->ToElement());
    }
};

};  // namespace Elysium
