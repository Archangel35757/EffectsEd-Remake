// Developer-only combined GLSL source, using Rend2-style section markers.
#pragma once
#include <string>

namespace efx::render {

inline bool splitExternalGLSL(const std::string& text, std::string& vertex,
                              std::string& fragment) {
    const std::string v = "/*[Vertex]*/";
    const std::string f = "/*[Fragment]*/";
    const auto begin = text.find(v);
    const auto end = text.find(f);
    if (begin == std::string::npos || end == std::string::npos ||
        end < begin + v.size() ||
        text.find(v, begin + v.size()) != std::string::npos ||
        text.find(f, end + f.size()) != std::string::npos)
        return false;
    const auto vertexText = text.substr(begin + v.size(), end - begin - v.size());
    const auto fragmentText = text.substr(end + f.size());
    if (vertexText.find_first_not_of(" \t\r\n") == std::string::npos ||
        fragmentText.find_first_not_of(" \t\r\n") == std::string::npos)
        return false;
    vertex = vertexText;
    fragment = fragmentText;
    return true;
}

}  // namespace efx::render
