#include "efx/scene_project.h"
#include <iomanip>
#include <sstream>
#include <unordered_set>
#include <cctype>
#include <algorithm>

namespace efx::project {
namespace {
bool sceneKey(const std::string& key) {
    static const std::unordered_set<std::string> keys = {
        "drawAxes","drawRoom","drawGrid","drawRulers","drawMinorGrid","gridBase","gridMajorFeet",
        "independentRoomGrid","legacyDrawOrder","drawWindVector","worldScale","roomStyle","roomTexture",
        "squareOutdoorDefaults","terrainWidth","terrainLength","terrainElevation","terrainSpacing",
        "terrainWireframe","terrainMaterial","terrainColourOverride","terrainColour",
        "surfaceMaterial","surfaceShape","surfaceMotion","seaState",
        "sunEnabled","sunDirection","sunAmbient","drawSunDisc","celestialBody",
        "windFlagPos","windGravity","applyWindToEffects","drawWindZones","drawAirflowVectors",
        "freezeWind","globalWind","localWind","orientation"
    };
    return keys.count(key) != 0;
}
std::string filterSettings(const std::string& text, bool scene) {
    std::istringstream in(text);
    std::ostringstream out;
    for (std::string line; std::getline(in,line);) {
        const auto eq = line.find('=');
        if (eq != std::string::npos && sceneKey(line.substr(0,eq)) == scene)
            out << line << '\n';
    }
    return out.str();
}
bool isEffectPath(const std::string& p) {
    if (p.size() < 5 || p.find_first_of("\r\n") != std::string::npos ||
        p.find('\0') != std::string::npos) return false;
    std::string extension = p.substr(p.size()-4);
    std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return char(std::tolower(c));});
    return extension == ".efx";
}
}
std::string writeScene(const Scene& scene) {
    if (!isEffectPath(scene.effectPath)) return {};
    std::ostringstream out;
    out << "EFXSCN\n" << "effect=" << std::quoted(scene.effectPath) << '\n'
        << filterSettings(scene.environment.toIni(),true);
    return out.str();
}
bool readScene(const std::string& text, Scene& result) {
    if (text.size() > 1024*1024) return false;
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in,line)) return false;
    if (!line.empty() && line.back()=='\r') line.pop_back();
    if (line!="EFXSCN") return false;
    Scene scene;
    bool effectSeen = false;
    std::ostringstream fields;
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.rfind("effect=",0)==0) {
            if (effectSeen) return false;
            std::istringstream ref(line.substr(7));
            if (!(ref >> std::quoted(scene.effectPath)) || !isEffectPath(scene.effectPath)) return false;
            ref >> std::ws;
            if (!ref.eof()) return false;
            effectSeen = true;
        } else {
            const auto eq = line.find('=');
            if (eq != std::string::npos && sceneKey(line.substr(0,eq))) fields << line << '\n';
        }
    }
    if (!effectSeen) return false;
    scene.environment = layout::Settings::fromIni(fields.str());
    result = std::move(scene);
    return true;
}
void applyScene(const Scene& scene, layout::Settings& current) {
    current = layout::Settings::fromIni(filterSettings(current.toIni(),false) +
                                      filterSettings(scene.environment.toIni(),true));
}
} // namespace efx::project
