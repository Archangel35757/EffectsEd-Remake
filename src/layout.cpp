#include "efx/layout.h"

#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <vector>
#include <iomanip>

namespace efx::layout {
void Settings::resetScene() {
    Settings fresh;
    fresh.split=split; fresh.window=window; fresh.themeId=themeId;
    fresh.languageCode=languageCode;fresh.rendererCode=rendererCode;fresh.externalGLSL=externalGLSL;
    fresh.gamePath=gamePath;fresh.extraGamePaths=extraGamePaths;fresh.recentFiles=recentFiles;
    fresh.worldScale=worldScale;fresh.playSounds=playSounds;fresh.showStatusBar=showStatusBar;
    fresh.showMainToolbar=showMainToolbar;fresh.showEffectsToolbar=showEffectsToolbar;
    fresh.showPlaybackToolbar=showPlaybackToolbar;fresh.showWorldToolbar=showWorldToolbar;
    fresh.resetRepeatRateOnStart=resetRepeatRateOnStart;fresh.checkUpdates=checkUpdates;
    fresh.lastChangelogRevision=lastChangelogRevision;fresh.openLibraryOnStart=openLibraryOnStart;
    fresh.segmentRowHeight=segmentRowHeight;fresh.invertMouseY=invertMouseY;
    fresh.legacyDrawOrder=legacyDrawOrder;
    for(bool& enabled:fresh.windEnabled)enabled=false;
    *this=std::move(fresh);
}

namespace {

// Reihenfolge und Beschriftungen wie im Original. "10 units/foot (WARS)"
// stand dort an erster Stelle und hatte bei mir gefehlt — WARS ist Star Wars
// Jedi Knight, also genau das Spiel, um das es geht.
const WorldScale kScales[] = {
    {i18n::Str::Scale8, 8.0f},
    {i18n::Str::Scale10, 10.0f},
    {i18n::Str::ScaleJka, 16.0f},
};

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

void writeVec(std::ostream& out, const wind::Vec& v) { out << ' ' << v.x << ' ' << v.y << ' ' << v.z; }
bool readVec(std::istream& in, wind::Vec& v) {
    return bool(in >> v.x >> v.y >> v.z) && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
void writeZone(std::ostream& out, const wind::Zone& z) {
    out << int(z.mode);
    writeVec(out,z.minimum); writeVec(out,z.maximum); writeVec(out,z.velocityMin); writeVec(out,z.velocityMax);
    writeVec(out,z.mode==wind::Constant||z.mode==wind::LocalConstant?z.current:wind::Vec());
    out << ' ' << z.durationMin << ' ' << z.durationMax << ' ' << z.calmMin << ' ' << z.calmMax
        << ' ' << z.calmChance << ' ' << z.maxDelta << ' ' << z.intermittent;
    const auto& c=z.cylinder;
    writeVec(out,c.origin); writeVec(out,c.axis); writeVec(out,c.flow);
    out << ' ' << c.radius << ' ' << c.height << ' ' << c.core << ' ' << c.hub << ' ' << c.edge
        << ' ' << int(c.tangential) << ' ' << int(c.axial) << ' ' << int(c.heightProfile)
        << ' ' << z.strengthMin << ' ' << z.strengthMax << ' ' << c.axialEdge;
}
bool readZone(std::istream& in, wind::Zone& z) {
    int mode=0,t=0,a=0,h=0; if (!(in>>mode) || mode<0 || mode>wind::LocalCylinder) return false;
    wind::Zone q(static_cast<wind::Mode>(mode));
    if (!readVec(in,q.minimum)||!readVec(in,q.maximum)||!readVec(in,q.velocityMin)||
        !readVec(in,q.velocityMax)||!readVec(in,q.current)) return false;
    if (!(in>>q.durationMin>>q.durationMax>>q.calmMin>>q.calmMax>>q.calmChance>>q.maxDelta>>q.intermittent)) return false;
    auto& c=q.cylinder;
    if (!readVec(in,c.origin)||!readVec(in,c.axis)||!readVec(in,c.flow)) return false;
    if (!(in>>c.radius>>c.height>>c.core>>c.hub>>c.edge>>t>>a>>h)) return false;
    in >> std::ws;
    if (!in.eof()) {
        if (!(in>>q.strengthMin>>q.strengthMax) || !(q.strengthMin>=0 && q.strengthMin<=q.strengthMax && q.strengthMax<=1)) return false;
    }
    in >> std::ws;
    if(!in.eof() && (!(in>>c.axialEdge)||!std::isfinite(c.axialEdge)||c.axialEdge<0)) return false;
    if (!std::isfinite(q.calmChance)||!std::isfinite(q.maxDelta)||!std::isfinite(c.radius)||
        !std::isfinite(c.height)||!std::isfinite(c.core)||!std::isfinite(c.hub)||!std::isfinite(c.edge)) return false;
    if (q.durationMin<1||q.durationMax<q.durationMin||q.calmMin<1||q.calmMax<q.calmMin||
        q.calmChance<0||q.calmChance>1||q.maxDelta<0||t<0||t>1||a<0||a>3||h<0||h>2) return false;
    if (q.velocityMin.x>q.velocityMax.x||q.velocityMin.y>q.velocityMax.y||q.velocityMin.z>q.velocityMax.z) return false;
    if (q.mode==wind::LocalCylinder && (!(c.radius>0&&c.height>0&&c.core>0&&c.core<c.radius)||
        !(c.axis.x!=0||c.axis.y!=0||c.axis.z!=0)||c.hub<0||c.edge<0)) return false;
    if (q.mode==wind::LocalConstant && !(q.minimum.x<q.maximum.x&&q.minimum.y<q.maximum.y&&q.minimum.z<q.maximum.z)) return false;
    c.tangential=static_cast<wind::TangentialProfile>(t); c.axial=static_cast<wind::AxialProfile>(a);
    c.heightProfile=static_cast<wind::HeightProfile>(h); z=q; return true;
}
}  // namespace

const WorldScale* worldScales() { return kScales; }
int worldScaleCount() { return static_cast<int>(sizeof(kScales) / sizeof(kScales[0])); }

void Split::clampTo(float windowWidthPx, float windowHeightPx, float dpiScale) {
    const float minPanel = kMinPanelPx * dpiScale;
    const float minView = kMinViewPx * dpiScale;

    const float minProperties = kMinPropertiesPx * dpiScale;
    if (windowWidthPx > minProperties + minView) {
        float lowest = minProperties / windowWidthPx;
        float highest = 1.0f - minView / windowWidthPx;
        propertiesFraction = std::clamp(propertiesFraction, lowest, highest);
    } else if (windowWidthPx > minPanel + minView) {
        float lowest = minPanel / windowWidthPx;
        float highest = 1.0f - minView / windowWidthPx;
        propertiesFraction = std::clamp(propertiesFraction, lowest, highest);
    }

    if (windowHeightPx > minPanel + minView) {
        float lowest = minPanel / windowHeightPx;
        float highest = 1.0f - minView / windowHeightPx;
        listFraction = std::clamp(listFraction, lowest, highest);
    }
}

std::vector<std::string> Settings::allGamePaths() const {
    std::vector<std::string> out;
    if (!gamePath.empty()) out.push_back(gamePath);
    for (const auto& path : extraGamePaths) {
        if (path.empty()) continue;
        // Doppelte weglassen: sonst wird derselbe Ordner zweimal durchsucht,
        // und die Zaehlung im Dialog stimmt nicht mehr.
        bool known = false;
        for (const auto& seen : out) {
            if (seen == path) known = true;
        }
        if (!known) out.push_back(path);
    }
    return out;
}

std::string Settings::toIni() const {
    std::ostringstream out;
    out << "# EffectsEd — Einstellungen\n";
    out << "theme=" << themeId << "\n";
    out << "language=" << languageCode << "\n";
    out << "renderer=" << rendererCode << "\n";
    out << "externalGLSL=" << (externalGLSL ? 1 : 0) << "\n";
    out << "splitProperties=" << split.propertiesFraction << "\n";
    out << "splitList=" << split.listFraction << "\n";
    out << "windowX=" << window.x << "\n";
    out << "windowY=" << window.y << "\n";
    out << "windowW=" << window.width << "\n";
    out << "windowH=" << window.height << "\n";
    out << "windowMaximized=" << (window.maximized ? 1 : 0) << "\n";
    out << "drawAxes=" << (drawAxes ? 1 : 0) << "\n";
    out << "drawRoom=" << (roomStyle == 0 ? 1 : 0) << "\n";
    out << "drawGrid=" << (drawGrid ? 1 : 0) << "\n";
    out << "drawRulers=" << (drawRulers ? 1 : 0) << "\n";
    out << "drawMinorGrid=" << (drawMinorGrid ? 1 : 0) << "\n";
    out << "gridBase=" << gridBase << "\n";
    out << "gridMajorFeet=" << gridMajorFeetSetting << "\n";
    out << "legacyDrawOrder=" << (legacyDrawOrder ? 1 : 0) << "\n";
    out << "drawWindVector=" << (drawWindVector ? 1 : 0) << "\n";
    out << "playSounds=" << (playSounds ? 1 : 0) << "\n";
    out << "worldScale=" << worldScale << "\n";
    out << "timeScale=" << timeScale << "\n";
    out << "repeatRate=" << repeatRate << "\n";
    out << "repeat=" << (repeat ? 1 : 0) << "\n";
    out << "playbackMode=" << playbackMode << "\n";
    out << "playDuration=" << playDuration << "\n";
    out << "perFrameRespawn=" << (perFrameRespawn ? 1 : 0) << "\n";
    out << "animateSpawnPoint=" << (animateSpawnPoint ? 1 : 0) << "\n";
    out << "spawnVelocityX=" << spawnVelocity[0] << "\n";
    out << "spawnVelocityY=" << spawnVelocity[1] << "\n";
    out << "spawnVelocityZ=" << spawnVelocity[2] << "\n";
    out << "spawnResetSeconds=" << spawnResetSeconds << "\n";
    out << "orientation=" << orientation << "\n";
    out << "showStatusBar=" << (showStatusBar ? 1 : 0) << "\n";
    out << "showMainToolbar=" << (showMainToolbar ? 1 : 0) << "\n";
    out << "showEffectsToolbar=" << (showEffectsToolbar ? 1 : 0) << "\n";
    out << "showPlaybackToolbar=" << (showPlaybackToolbar ? 1 : 0) << "\n";
    out << "showWorldToolbar=" << (showWorldToolbar ? 1 : 0) << "\n";
    out << "resetRepeatRate=" << (resetRepeatRateOnStart ? 1 : 0) << "\n";
    out << "checkUpdates=" << (checkUpdates ? 1 : 0) << "\n";
    out << "lastChangelogRevision=" << lastChangelogRevision << "\n";
    out << "openLibraryOnStart=" << (openLibraryOnStart ? 1 : 0) << "\n";
    out << "segmentRowHeight=" << segmentRowHeight << "\n";
    out << "preRoll=" << (preRoll ? 1 : 0) << "\n";
    out << "independentRoomGrid=1\n";
    out << "invertMouseY=" << (invertMouseY ? 1 : 0) << "\n";
    out << "roomTexture=" << roomTexture << "\n";
    out << "effectTextured=" << (effectTextured ? 1 : 0) << "\n";
    out << "effectWireframe=" << (effectWireframe ? 1 : 0) << "\n";
    out << "effectOverdraw=" << (effectOverdraw ? 1 : 0) << "\n";
    out << "gamePath=" << gamePath << "\n";
    // Je Pfad eine eigene Zeile: ein Trennzeichen waere in Windows-Pfaden
    // immer irgendwo enthalten.
    for (const auto& path : extraGamePaths) {
        out << "extraGamePath=" << path << "\n";
    }
    out << "windDirection=" << windDirection[0] << " " << windDirection[1]
        << " " << windDirection[2] << "\n";
    out << "windSpeed=" << windSpeed << "\n";
    out << "windFlagPos=" << windFlagPos[0] << " " << windFlagPos[1] << " " << windFlagPos[2] << "\n";
    out << "windGravity=" << windGravity << "\n";

    out << "drawWindZones=" << drawWindZones << "\ndrawAirflowVectors=" << drawAirflowVectors << "\nfreezeWind=" << freezeWind << "\n";
    for (int i=0;i<3;++i) { out << "globalWind=" << i << ' ' << windEnabled[i] << ' '; writeZone(out,globalWind[i]); out << '\n'; }
    for (const auto& item:localWind) {
        out << "localWind=" << std::quoted(item.name) << ' ' << item.enabled << ' '; writeZone(out,item.zone); out << '\n';
    }
    out << "roomStyle=" << roomStyle << "\n";
    out << "squareOutdoorDefaults=1\n";
    out << "surfaceMaterial=" << int(surface.material) << "\n";
    out << "surfaceShape=" << int(surface.shape) << "\n";
    out << "surfaceMotion=" << int(surface.motion) << "\n";
    out << "seaState=" << surface.seaState << "\n";
    out << "terrainWidth=" << terrainWidth << "\n";
    out << "terrainLength=" << terrainLength << "\n";
    out << "terrainElevation=" << terrainElevation << "\n";
    out << "terrainSpacing=" << terrainSpacing << "\n";
    out << "terrainWireframe=" << (terrainWireframe ? 1 : 0) << "\n";
    out << "terrainMaterial=" << terrainMaterial << "\n";
    out << "terrainColourOverride=" << (terrainColourOverride ? 1 : 0) << "\n";
    out << "terrainColour=" << terrainColour[0] << " " << terrainColour[1] << " "
        << terrainColour[2] << "\n";
    // Ein Eintrag je Zeile. Pfade koennen alles enthalten ausser einem
    // Zeilenumbruch — ein Trennzeichen innerhalb der Zeile waere unsicher.
    for (const auto& path : recentFiles) {
        out << "recentFile=" << path << "\n";
    }
    const auto legacySun=scene::celestialDirection(celestial[1]);
    out << "sunEnabled=" << (celestial[1].enabled ? 1 : 0) << "\n";
    out << "sunDirection=" << legacySun.x << " " << legacySun.y << " "
        << legacySun.z << "\n";
    out << "sunAmbient=" << sunAmbient << "\n";
    out << "drawSunDisc=" << (!celestial[1].hidden ? 1 : 0) << "\n";
    for (size_t i=0;i<celestial.size();++i) {
        const auto& b=celestial[i];
        out << "celestialBody=" << i << ' ' << b.enabled << ' ' << b.hidden << ' '
            << b.elevation << ' ' << b.compass << ' ' << b.size << ' ' << b.brightness << ' '
            << b.glow << ' ' << b.blur << ' ' << b.colour[0] << ' ' << b.colour[1] << ' '
            << b.colour[2] << ' ' << b.phase << "\n";
    }
    return out.str();
}

Settings Settings::fromIni(const std::string& text) {
    Settings s;
    bool sawPlaybackMode = false;
    bool sawCelestial = false;
    bool independentRoomGrid = false;
    bool sawRoomStyle = false, sawDrawRoom = false;
    bool squareOutdoorDefaults = false;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string value = trim(line.substr(eq + 1));

        // strtof liest auch "nan" und "inf". Ein NaN ueberlebt jede Pruefung
        // der Form "x <= 0" und machte etwa die Uhr dauerhaft NaN; dann
        // lieber 0, das die Pruefungen unten auf die Voreinstellung setzen.
        auto toFloat = [&] {
            const float parsed = std::strtof(value.c_str(), nullptr);
            return std::isfinite(parsed) ? parsed : 0.0f;
        };
        auto toInt = [&] { return std::atoi(value.c_str()); };
        auto toBool = [&] { return toInt() != 0; };

        if (key == "theme") s.themeId = value;
        else if (key == "language") s.languageCode = value;
        else if (key == "renderer") s.rendererCode = value;
        else if (key == "externalGLSL") s.externalGLSL = toBool();
        else if (key == "splitProperties") s.split.propertiesFraction = toFloat();
        else if (key == "splitList") s.split.listFraction = toFloat();
        else if (key == "windowX") { s.window.x = toInt(); s.window.valid = true; }
        else if (key == "windowY") s.window.y = toInt();
        else if (key == "windowW") s.window.width = toInt();
        else if (key == "windowH") s.window.height = toInt();
        else if (key == "windowMaximized") s.window.maximized = toBool();
        else if (key == "drawAxes") s.drawAxes = toBool();
        else if (key == "drawRoom") { s.drawRoom = toBool(); sawDrawRoom = true; }
        else if (key == "drawGrid") s.drawGrid = toBool();
        else if (key == "drawRulers") s.drawRulers = toBool();
        else if (key == "drawMinorGrid") s.drawMinorGrid = toBool();
        else if (key == "gridBase") s.gridBase = toInt();
        else if (key == "gridMajorFeet") s.gridMajorFeetSetting = toInt();
        else if (key == "legacyDrawOrder") s.legacyDrawOrder = toBool();
        // Alter Name derselben Sache — Einstellungsdateien von frueher
        // sollen weiter gelten.
        else if (key == "drawWireframe") s.drawGrid = toBool();
        else if (key == "drawWindVector") s.drawWindVector = toBool();
        else if (key == "playSounds") s.playSounds = toBool();
        else if (key == "worldScale") s.worldScale = toFloat();
        else if (key == "timeScale") s.timeScale = toFloat();
        else if (key == "repeatRate") s.repeatRate = toFloat();
        else if (key == "repeat") s.repeat = toBool();
        else if (key == "playbackMode") { s.playbackMode = toInt(); sawPlaybackMode = true; }
        else if (key == "playDuration") s.playDuration = toFloat();
        else if (key == "perFrameRespawn") s.perFrameRespawn = toBool();
        else if (key == "animateSpawnPoint") s.animateSpawnPoint = toBool();
        else if (key == "spawnVelocityX") s.spawnVelocity[0] = toFloat();
        else if (key == "spawnVelocityY") s.spawnVelocity[1] = toFloat();
        else if (key == "spawnVelocityZ") s.spawnVelocity[2] = toFloat();
        else if (key == "spawnResetSeconds") s.spawnResetSeconds = toFloat();
        else if (key == "orientation") s.orientation = toInt();
        else if (key == "showStatusBar") s.showStatusBar = toBool();
        else if (key == "showMainToolbar") s.showMainToolbar = toBool();
        else if (key == "showEffectsToolbar") s.showEffectsToolbar = toBool();
        else if (key == "showPlaybackToolbar") s.showPlaybackToolbar = toBool();
        else if (key == "showWorldToolbar") s.showWorldToolbar = toBool();
        else if (key == "resetRepeatRate") s.resetRepeatRateOnStart = toBool();
        else if (key == "checkUpdates") s.checkUpdates = toBool();
        else if (key == "lastChangelogRevision") s.lastChangelogRevision = toInt();
        else if (key == "openLibraryOnStart") s.openLibraryOnStart = toBool();
        else if (key == "segmentRowHeight") s.segmentRowHeight = toFloat();
        else if (key == "preRoll") s.preRoll = toBool();
        // "gridOnWalls" (alt) hatte keine Wirkung und wird nicht uebernommen.
        else if (key == "gridOverRoom") s.gridOverRoom = toBool();
        else if (key == "independentRoomGrid") independentRoomGrid = toBool();
        else if (key == "invertMouseY") s.invertMouseY = toBool();
        else if (key == "roomTexture") s.roomTexture = toInt();
        else if (key == "effectRenderMode") {
            // Alte Einstellungsdateien: eine Art aus dreien.
            const int mode = toInt();
            s.effectTextured = mode == 0;
            s.effectWireframe = mode == 1;
            s.effectOverdraw = mode == 2;
        }
        else if (key == "effectTextured") s.effectTextured = toBool();
        else if (key == "effectWireframe") s.effectWireframe = toBool();
        else if (key == "effectOverdraw") s.effectOverdraw = toBool();
        else if (key == "gamePath") s.gamePath = value;
        else if (key == "extraGamePath") {
            if (!value.empty()) s.extraGamePaths.push_back(value);
        }
        else if (key == "windDirection") {
            std::istringstream parts(value);
            for (int i = 0; i < 3; ++i) parts >> s.windDirection[i];
        }
        else if (key == "windSpeed") s.windSpeed = toFloat();
        else if (key == "windFlagPos") {
            std::istringstream parts(value);
            parts >> s.windFlagPos[0] >> s.windFlagPos[1];
            parts >> s.windFlagPos[2];
        }
        else if (key == "windGravity") s.windGravity=toFloat();
        else if (key == "applyWindToEffects") { /* obsolete: segment flag now owns wind */ }
        else if (key == "drawWindZones") s.drawWindZones=toBool();
        else if (key == "drawAirflowVectors") s.drawAirflowVectors=toBool();
        else if (key == "freezeWind") s.freezeWind=toBool();
        else if (key == "globalWind") {
            std::istringstream parts(value); int i=0; bool active=false; wind::Zone z;
            if (parts>>i>>active && i>=0 && i<3 && readZone(parts,z) && int(z.mode)==i) {
                s.windEnabled[i]=active; s.globalWind[i]=z;
            }
        }
        else if (key == "localWind") {
            std::istringstream parts(value); Settings::LocalWind item;
            if (parts>>std::quoted(item.name)>>item.enabled && readZone(parts,item.zone) && item.zone.localZone() &&
                s.localWind.size()<wind::Field::Capacity) s.localWind.push_back(item);
        }
        else if (key == "roomStyle") { s.roomStyle = toInt(); sawRoomStyle = true; }
        else if (key == "squareOutdoorDefaults") squareOutdoorDefaults = toBool();
        else if (key == "surfaceMaterial") s.surface.material = static_cast<environment::Material>(toInt());
        else if (key == "surfaceShape") s.surface.shape = static_cast<environment::Shape>(toInt());
        else if (key == "surfaceMotion") s.surface.motion = static_cast<environment::Motion>(toInt());
        else if (key == "seaState") s.surface.seaState = toInt();
        else if (key == "terrainWidth") s.terrainWidth = toFloat();
        else if (key == "terrainLength") s.terrainLength = toFloat();
        else if (key == "terrainElevation") s.terrainElevation = toFloat();
        else if (key == "terrainSpacing") s.terrainSpacing = toFloat();
        else if (key == "terrainWireframe") s.terrainWireframe = toBool();
        else if (key == "terrainMaterial") s.terrainMaterial = value.substr(0, 255);
        else if (key == "terrainColourOverride") s.terrainColourOverride = toBool();
        else if (key == "terrainColour") {
            std::istringstream parts(value);
            float rgb[3];
            if (parts >> rgb[0] >> rgb[1] >> rgb[2]) {
                for (int k = 0; k < 3; ++k)
                    s.terrainColour[k] = std::isfinite(rgb[k]) ? std::clamp(rgb[k], 0.0f, 1.0f)
                                                               : 150.0f / 255.0f;
            }
        }
        else if (key == "recentFile") {
            if (!value.empty() &&
                s.recentFiles.size() < Settings::kMaxRecentFiles) {
                s.recentFiles.push_back(value);
            }
        }
        else if (key == "celestialBody") {
            std::istringstream parts(value);
            int i, enabled, hidden;
            scene::CelestialBody b;
            if (parts >> i >> enabled >> hidden >> b.elevation >> b.compass >> b.size
                >> b.brightness >> b.glow >> b.blur >> b.colour[0] >> b.colour[1] >> b.colour[2] >> b.phase
                && i>=0 && i<5) {
                b.enabled=enabled!=0; b.hidden=hidden!=0;
                scene::normalizeCelestial(b); s.celestial[i]=b; sawCelestial=true;
            }
        }
        else if (key == "sunEnabled") s.sunEnabled = toBool();
        else if (key == "sunAmbient") s.sunAmbient = toFloat();
        else if (key == "drawSunDisc") s.drawSunDisc = toBool();
        else if (key == "sunDirection") {
            std::istringstream parts(value);
            for (int i = 0; i < 3; ++i) parts >> s.sunDirection[i];
        }
        // Unbekannte Schluessel werden uebergangen: eine aeltere Fassung des
        // Programms soll eine neuere Einstellungsdatei lesen koennen, ohne zu
        // klagen.
    }

    // Gerettete Werte sind nicht zwangslaeufig vernuenftig. Ein minimiertes
    // Fenster wird als normal gespeichert, eine unsinnige Groesse verworfen —
    // dieselbe Vorsichtsmassnahme wie bei g2c.
    if (s.window.width < 640 || s.window.height < 480) {
        s.window.valid = false;
    }
    if (s.window.width > 32000 || s.window.height > 32000) {
        s.window.valid = false;
    }
    s.split.propertiesFraction = std::clamp(s.split.propertiesFraction, 0.05f, 0.8f);
    s.split.listFraction = std::clamp(s.split.listFraction, 0.05f, 0.8f);
    if (!(s.timeScale > 0.0f && s.timeScale <= 100.0f)) s.timeScale = 1.0f;
    if (s.worldScale != 8.0f && s.worldScale != 10.0f && s.worldScale != 16.0f) s.worldScale = 10.0f;
    if (s.gridBase != 8 && s.gridBase != 10) s.gridBase = 0;
    {
        const int eight[] = {1,2,4,8,16,32,64,128};
        const int ten[] = {1,2,5,10,20,50,100,200};
        const int* values = s.gridSubdivision() == 8 ? eight : ten;
        if (std::find(values, values + 8, s.gridMajorFeetSetting) == values + 8)
            s.gridMajorFeetSetting = 0;
    }
    if (s.orientation < 0 || s.orientation > 5) s.orientation = 0;
    if (s.roomTexture < 0 || s.roomTexture > 7) s.roomTexture = 0;
    s.updateRenderMode();
    // Ein Nullvektor waere keine Richtung; dann lieber die Voreinstellung.
    if (s.windDirection[0] == 0.0f && s.windDirection[1] == 0.0f &&
        s.windDirection[2] == 0.0f) {
        s.windDirection[0] = 1.0f;
    }
    if (s.windSpeed <= 0.0f) s.windSpeed = 1.0f;
    // Eine unsinnige Stelle zurueckholen: eine Fahne zehn Kilometer neben dem
    // Raum ist unsichtbar, und man findet sie nicht wieder.
    for (float& value : s.windFlagPos) {
        if (!(value > -100000.0f && value < 100000.0f)) value = 0.0f;
    }
    // Import older settings without allowing contradictory checkmarks.
    // Explicit Floor/Nothing/Terrain always win over a stale Draw Room bit.
    // An old Enclosed + Draw Room off means the legacy floor-only view.
    if (!sawRoomStyle && sawDrawRoom) s.roomStyle = s.drawRoom ? 0 : 1;
    if (s.roomStyle == 0 && sawDrawRoom && !s.drawRoom) s.roomStyle = 1;
    if (!independentRoomGrid) s.drawGrid = s.drawGrid || s.gridOverRoom;
    s.setRoomStyle(s.roomStyle);
    s.gridOverRoom = false;
    // Migrate the old shipped rectangle once. Subsequent explicit custom
    // dimensions, including the old rectangle if chosen again, are retained.
    if (!squareOutdoorDefaults && s.terrainWidth == 800.0f && s.terrainLength == 1200.0f) {
        s.terrainWidth = s.terrainLength = scene::kOutdoorSize;
    }
    if (!(s.terrainWidth > 0.0f && s.terrainWidth <= 65536.0f &&
          s.terrainLength > 0.0f && s.terrainLength <= 65536.0f &&
          s.terrainSpacing >= 0.01f && s.terrainSpacing <= 65536.0f) ||
        (std::ceil(static_cast<double>(s.terrainWidth) / s.terrainSpacing) + 1.0) *
        (std::ceil(static_cast<double>(s.terrainLength) / s.terrainSpacing) + 1.0) > 1048576.0) {
        s.terrainWidth = scene::kOutdoorSize;
        s.terrainLength = scene::kOutdoorSize;
        s.terrainSpacing = 8.0f;
    }
    environment::normalize(s.surface);
    if (std::fabs(s.terrainElevation) > 65536.0f) s.terrainElevation = 0.0f;
    // Aeltere Einstellungsdateien kennen nur "repeat" — ihre Wahl gilt.
    if (!sawPlaybackMode) s.playbackMode = s.repeat ? 1 : 0;
    if (s.playbackMode < 0 || s.playbackMode > 2) s.playbackMode = 1;
    if (!(s.playDuration >= 0.0f && s.playDuration <= 600.0f)) s.playDuration = 2.0f;
    if (!(s.spawnResetSeconds >= 0.0f && s.spawnResetSeconds <= 600.0f)) s.spawnResetSeconds = 1.0f;
    for (float& v : s.spawnVelocity) {
        if (!(v >= -4000.0f && v <= 4000.0f)) v = 0.0f;
    }
    if (s.sunAmbient < 0.0f || s.sunAmbient > 1.0f) s.sunAmbient = 0.35f;
    // Eine Sonne ohne Richtung waere keine — dann lieber die Voreinstellung.
    if (s.sunDirection[0] == 0.0f && s.sunDirection[1] == 0.0f &&
        s.sunDirection[2] == 0.0f) {
        s.sunDirection[2] = 1.0f;
    }

    if(!sawCelestial) {
        const auto d=camera::normalise({s.sunDirection[0],s.sunDirection[1],s.sunDirection[2]});
        auto& b=s.celestial[1];
        b.enabled=s.sunEnabled; b.hidden=!s.drawSunDisc || !b.enabled;
        b.elevation=std::asin(std::clamp(d.z,-1.0f,1.0f))*57.2957795f;
        b.compass=std::atan2(d.y,d.x)*57.2957795f;
        scene::normalizeCelestial(b);
    }
    return s;
}

void Settings::addRecentFile(const std::string& path) {
    if (path.empty()) return;

    // Schon dabei? Dann herausnehmen und vorn wieder einfuegen.
    for (size_t i = 0; i < recentFiles.size(); ++i) {
        if (recentFiles[i] == path) {
            recentFiles.erase(recentFiles.begin() + static_cast<ptrdiff_t>(i));
            break;
        }
    }
    recentFiles.insert(recentFiles.begin(), path);
    if (recentFiles.size() > kMaxRecentFiles) {
        recentFiles.resize(kMaxRecentFiles);
    }
}

}  // namespace efx::layout
