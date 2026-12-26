// Die Geometrie des Testraums.
//
// Was das Original zeigt: ein Kasten mit Wänden, ein Bodengitter mit einem Fuß
// je Quadrat und drei Achsen im Ursprung, 16 Einheiten lang. Ravens Anleitung
// nennt diese Maße ausdrücklich.
//
// Erzeugt wird alles hier, ohne Grafikschnittstelle — beide Renderer bekommen
// dieselben Punkte und Linien. Damit lässt sich prüfen, ob das Gitter
// tatsächlich einen Fuß Abstand hat, statt es auf dem Bildschirm abzumessen.
#pragma once

#include "efx/wind.h"
#include <cstdint>
#include <vector>

#include "efx/camera.h"

namespace efx::scene {

struct Vertex {
    float pos[3];
    float uv[2];
    uint32_t colour;  // RGBA, gepackt
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
};

// Native preview terrain uses its own 32-bit indices. The legacy Mesh above
// remains unchanged for room geometry and dynamic FX.
struct TerrainVertex {
    float pos[3];
    float uv[2];
    uint32_t colour;
    float normal[3];
};

struct TerrainMesh {
    std::vector<TerrainVertex> vertices;
    std::vector<uint32_t> indices;
};

// Shared default for Floor Only and tessellated Terrain/Ocean. The full
// square and both half-extents are multiples of 80, 20 and 16 units.
constexpr float kOutdoorSize = 1280.0f;
struct TerrainSettings {
    float width = kOutdoorSize;
    float length = kOutdoorSize;
    float elevation = -20.0f;
    float spacing = 8.0f;
    uint32_t colour = 0xFFFFFFFFu;
};

// Allocation guard for interactive preview. Invalid dimensions, spacing or
// excessive subdivisions return an empty mesh, never a truncated mesh.
constexpr uint32_t kMaxTerrainVertices = 1048576u;
TerrainMesh buildTerrain(const TerrainSettings& settings);
struct LineSet {
    std::vector<Vertex> vertices;  // paarweise: Anfang, Ende
};

// Maße des Raums, in Fuß. Wird mit dem Weltmaßstab in Einheiten umgerechnet.
// Original legacy room reference (historical); revised enclosed room below.
//
// Gemessen am Original (Disassembly von EffectsEd.exe, gegen Fotos der
// Grundansicht bei 10 und 16 Einheiten je Fuss geprueft, Abweichung unter
// einem Bildpunkt; scratchpad agentA/ROOM-GEOMETRY.md, 1.10.2026):
//
//   x -100..+100, y -140..+140, Boden z = -20, Decke z = +60
//
// Der Ursprung des Effekts schwebt also 20 Einheiten ueber dem Boden, und
// der Raum haengt NICHT vom Weltmassstab ab — der verschiebt nur die Kamera.
// Vorher: 32 x 48 x 20 Fuss, mit dem Massstab skaliert, Ursprung auf dem
// Boden. Geschaetzt, nicht gemessen; der Bildeindruck war ein anderer.
struct RoomSize {
    // Enclosed preview room: 320 x 480 x 160; scale-specific floor height.
    // Ground extents remain independent.
    float halfX = 160.0f;
    float halfY = 240.0f;
    float floorZ = -20.0f;
    float ceilingZ = 140.0f;
    // Ohne Raum (Draw Room aus): eine grosse Bodenflaeche auf Bodenhoehe.
    float groundHalfX = kOutdoorSize * 0.5f;
    float groundHalfY = kOutdoorSize * 0.5f;
    // Gitter im Drahtgittermodus: 20 Einheiten je Feld auf jeder Flaeche
    // (das Handbuch sagt "one foot", gemessen sind es 20 Einheiten).
    static RoomSize forWorldScale(float scale) {
        RoomSize size;
        if (scale == 8.0f || scale == 16.0f) {
            size.floorZ = -16.0f;
            size.ceilingZ = 144.0f;
        }
        return size;
    }

    float height() const { return ceilingZ - floorZ; }
    float centreZ() const { return (floorZ + ceilingZ) * 0.5f; }
};

// Die Wandtexturen des Testraums: Ziegel, Erde, Putz.
//
// **Gerechnet, nicht geladen.** Das Original liefert `brick.jpg`, `dirt.jpg`
// und `stucco.jpg` mit; wir haben sie nicht und dürften sie auch nicht
// beilegen. Ein Menüpunkt, der nichts tut, ist aber schlechter als ein
// gerechnetes Muster — und für die Aufgabe, ein Gefühl für Maßstab und
// Entfernung zu geben, reicht ein Muster vollkommen.
//
// Ergebnis ist RGBA, `size` × `size` Bildpunkte, nahtlos kachelbar.
// Keep original persisted material IDs 0-4 unchanged.
enum class WallTexture { None, Brick, Dirt, Stucco, Tile, Ice, Sand, Snow, Grass, Rock, Liquid };
int wallTextureResolution(WallTexture kind);
// Measurement lattice and material repeat are intentionally independent.
constexpr float roomMajorGridSize(float worldScale) { return worldScale == 10.0f ? 20.0f : 16.0f; }
constexpr float roomTileSize() { return 80.0f; }
// Map the procedural Room/Floor texture. Tile walls start at floor height
// so every enclosed face has complete panels; horizontal UVs stay on the
// origin-based grid, including the centered Floor Only plane.
void mapRoomTextureUV(Mesh& mesh, const RoomSize& size, WallTexture kind);

std::vector<unsigned char> buildWallTexture(WallTexture kind, int size,
                                            uint32_t baseColour);

// Die Grundfarbe einer Wandart.
//
// An Ravens Dateien GEMESSEN, nicht geschätzt — sie liegen als Vergleich vor,
// beilegen dürfen wir sie nicht:
//
//     stucco.jpg  256×256  mittlere Helligkeit 138.5  Streuung 21.7  R144 G140 B115
//     dirt.jpg    128×128  mittlere Helligkeit  93.7  Streuung 10.7  R128 G84  B55
//     brick.jpg   256×256  mittlere Helligkeit 103.0  Streuung 21.4  R129 G96  B73
//
// Vorher trugen unsere Muster gar keine Farbe: sie waren neutrales Hellgrau
// und wurden mit der Wandfarbe des Themas multipliziert. Bei einem dunklen
// Thema ergab das einen grünlichen Raum — im Vergleich mit dem Original fiel
// das sofort auf.
uint32_t wallColourOf(WallTexture kind);

// Wie der Testraum aussehen soll.
//
// Der geschlossene Kasten ist die Voreinstellung, wie im Original: er gibt
// einem sofort ein Gefühl für Maßstab, weil Wände und Decke in bekanntem
// Abstand stehen.
//
// Draußen ist die zweite Art, und sie ist für manche Effekte die richtige —
// eine Explosion, die im Spiel unter freiem Himmel steht, sieht in einem
// engen Kasten falsch aus, weil die Wände sie beschneiden und die Beleuchtung
// nicht stimmt.
// Fixed back-to-front order: Sun 2, Sun 1, Moon 3, Moon 2, Moon 1.
struct CelestialBody {
    bool enabled = false, hidden = true;
    float elevation = 60, compass = 0, size = 4.4f;
    float brightness = 1, glow = 0.65f, blur = 0.12f;
    float colour[3] = {1, 0.98f, 0.94f};
    float phase = 180;
};
using CelestialBodies = std::array<CelestialBody, 5>;
CelestialBodies defaultCelestialBodies();
camera::Vec3 celestialDirection(const CelestialBody& body);
void normalizeCelestial(CelestialBody& body);
float moonIlluminatedFraction(float phase);
std::array<float,5> celestialVisibility(const CelestialBodies& bodies);
bool applyCelestialLighting(TerrainMesh& mesh, uint32_t baseColour,
    const CelestialBodies& bodies, const std::array<float,5>& visibility, float ambient, uint8_t alpha);

enum class RoomStyle {
    Enclosed,  // Boden, vier Wände, Decke
    OpenSky,   // persisted name: Floor Only, no sky or sun
    None,      // gar nichts
    TerrainSky, // native tessellated surface, separate from room mesh
};

// Sky dome with a black lower hemisphere, with no artificial terrain extension.
//
// Ohne Textur, absichtlich. Ein Himmel aus dem Spielordner wäre schöner, aber
// er hinge am Spielpfad — und die Vorschau soll auch ohne gesetzten Pfad
// brauchbar sein. Der Verlauf reicht, um oben von unten zu unterscheiden, und
// genau darum geht es.
//
// sunDirection zeigt **zur** Sonne. Um sie herum wird der Himmel heller.
Mesh buildSky(float radiusUnits, const camera::Vec3& sunDirection,
              uint32_t horizonColour, uint32_t zenithColour, uint32_t sunColour);

// Die Sonne als Scheibe am Himmel. Klein, aber sie sagt sofort, woher das
// Licht kommt.
Mesh buildSunDisc(const camera::Vec3& sunDirection, float radiusUnits,
                  float discSize, uint32_t colour);

// Wie stark eine Fläche von der Sonne beschienen wird.
//
// Lambert: der Kosinus zwischen Flächennormale und Sonnenrichtung, unten
// abgeschnitten. Dazu ein Grundanteil, damit abgewandte Flächen nicht schwarz
// werden — im Spiel gibt es immer etwas Streulicht, und eine schwarze Wand
// verrät nichts über den Effekt davor.
float sunLambert(const camera::Vec3& normal, const camera::Vec3& sunDirection,
                 float ambient);
// Re-shade from the unmodified base colour using each vertex's real normal.
// Return true only when at least one colour changes (GPU upload needed).
bool applyTerrainLighting(TerrainMesh& mesh, uint32_t baseColour,
                          const camera::Vec3& sunDirection, float ambient,
                          bool sunEnabled, uint8_t alpha);

// Der Kasten. Die Wände zeigen nach innen, sonst sieht man von außen hinein
// und von innen nichts.
//
// wallColour ist die Grundfarbe; Boden, Wände und Decke bekommen leicht
// verschiedene Helligkeiten, sonst verschwimmen die Kanten und man verliert
// jedes Gefühl für den Raum. Das Original löst das über sein Licht; wir backen
// es in die Eckpunkte, weil die Vorschau keine Beleuchtung braucht.
Mesh buildRoom(const RoomSize& size, float worldScale, uint32_t wallColour);

// Wie oben, aber mit Sonnenlicht in die Eckpunkte gebacken und wählbarer Art.
//
// OpenSky is the persisted Floor Only mode: no walls, sky or sun.
// includeWalls trennt Wände und Decke vom Boden.
//
// Das entspricht dem Knopf „Draw Room" des Originals — dessen Hilfetext lautet
// *„Draw the walls of the testing room"*. Ausgeschaltet bleibt der Boden
// stehen; nur die Wände verschwinden. Ich hatte den Knopf zuerst als „ganzer
// Raum" gelesen und damit auch den Boden mit abgeschaltet.
Mesh buildRoomLit(const RoomSize& size, float worldScale, uint32_t wallColour,
                  RoomStyle style, const camera::Vec3& sunDirection,
                  float ambient, bool sunEnabled, bool includeWalls = true);

// Bodengitter. Ein Quadrat je Fuß, jede zehnte Linie kräftiger — sonst zählt
// man beim Abschätzen einer Entfernung Linien.
// `walls`: das Gitter auch auf Wände und Decke legen, nicht nur auf den Boden.
//
// Der Boden allein sagt wenig über die Höhe eines Effekts — eine Flamme, die
// bis zur Decke reicht, sieht genauso aus wie eine halb so hohe, solange
// nichts danebensteht, woran man messen kann. Mit Gitter auf allen Flächen
// wird der Raum zum Maßstab.
// Die Kanten einer Flaeche als Linienpaare fuer das Drahtgitter, deckend in
// der Farbe der Ecken. Zwei aufeinanderfolgende Dreiecke mit gemeinsamer
// Kante gelten als Viereck und bekommen dessen vier Kanten OHNE die
// Diagonale (wie GL_QUADS im Original).
void appendWireEdges(const Mesh& mesh, std::vector<Vertex>& out);

// Major and minor intervals in game units; minor == 0 hides subdivisions.
struct GridIntervals { float major = 0, minor = 0; };
// The room's major spacing is locked to Tile; subdivisions coarsen from
// quarter-cell to half-cell, then disappear with distance. Never go finer.
GridIntervals roomGridIntervals(float worldScale, bool minors, float pixelsPerUnit,
                                GridIntervals previous = {});
struct GridColours { uint32_t minor, major, zero; };
// Pick a legible neutral grid on both dark and bright Room/Floor surfaces.
GridColours roomGridColours(uint32_t surfaceColour);
GridIntervals outdoorGridIntervals(float major, int base, bool minors,
                                   float pixelsPerUnit, GridIntervals previous = {}, float minimumMinor = 0);
enum GridFace : unsigned { GridFloor=1, GridCeiling=2, GridNegY=4, GridPosY=8,
                          GridNegX=16, GridPosX=32, GridAll=63 };
unsigned visibleGridFaces(const RoomSize& size, const camera::Vec3& eye, bool walls);
LineSet buildReferenceGrid(const RoomSize& size, GridIntervals intervals,
                           uint32_t minor, uint32_t major, uint32_t zero, bool walls, unsigned faces = GridAll);
int adaptiveGridLevel(float scale, float pixelsPerUnit, int previous);
LineSet buildGrid(const RoomSize& size, float worldScale, uint32_t colour,
                  uint32_t majorColour, bool walls = false, int level = 0);

// Die drei Achsen im Ursprung. 16 Einheiten lang, wie im Original.
// X rot, Y grün, Z blau — die Farben aus dem Bildschirmfoto.
LineSet buildAxes(float lengthUnits, uint32_t x, uint32_t y, uint32_t z);

// Der Windvektor des Originals ist keine starre Linie, sondern eine **Fahne**:
// ein Wimpel am Mast, der weht und dabei die Richtung wechselt.
//
// Das ist mehr als Zierde. Eine feste Linie sagt „der Wind kommt von dort";
// eine wehende Fahne sagt zusätzlich, wie stark er ist und dass er schwankt.
// Genau darum ging es Raven: der Wind sollte sich anfühlen wie Wind.
//
// (Dass die Engine den Wert nie ausliest, steht auf einem anderen Blatt —
// siehe ENTSCHEIDUNGEN.md. Als Anzeigehilfe bleibt die Fahne trotzdem nützlich.)
//
// seconds treibt die Bewegung. Die Richtung schwankt langsam um die
// eingestellte Grundrichtung, das Tuch wellt sich schneller.
//
// `footPosition` ist der Fußpunkt des Mastes. Er gehört **nicht** in den
// Ursprung, und zwar aus zwei Gründen:
//
//   - Dort entsteht der Effekt. Eine Anzeigehilfe, die mitten in dem steht,
//     was man beurteilen will, ist keine Hilfe.
//   - Der Ursprung ist der Zielpunkt der Umlaufkamera. Beim Drehen bleibt er
//     in der Bildmitte stehen — die Fahne sieht dann aus, als hinge sie an
//     der Kamera, obwohl sie stillsteht.
//
// Beides löst dieselbe Änderung: die Fahne gehört an den Rand.
// Editor wind probe. Fixed 40-unit pole and 40-unit inextensible centerline.
class WindPennant {
public:
    WindPennant();
    Mesh advance(const wind::Field& field, const camera::Vec3& foot,
                    float gravity, float seconds, uint32_t poleColour, uint32_t clothColour,
                    float worldScale=10.0f);
private:
    static constexpr int Segments=64;
    camera::Vec3 nodes_[Segments+1], base_[Segments+1], air_[Segments+1], lastFoot_;
    float phase_, accumulator_;
    bool initialized_;
};
LineSet buildWindZoneLines(const wind::Zone& zone, bool vectors, uint32_t colour, bool bounds=true);
// World-space handles shared by rendering and picking. AABB face IDs 1-6
// correspond to min/max X,Y,Z; cylinder IDs 7/8 are height/radius.
struct WindHandle { camera::Vec3 point, axis; int kind; };
std::vector<WindHandle> windZoneHandles(const wind::Zone& zone);
LineSet buildWindHandles(const wind::Zone& zone,float size,uint32_t colour);
bool resizeWindZone(wind::Zone& zone,int handle,float delta);
// Rotate a cylinder around its base by dragging its endpoint, keeping its
// height and radius unchanged. AABB local SP zones remain axis-aligned.
bool rotateWindCylinder(wind::Zone& zone,const camera::Vec3& endpointDelta);
// Bounding sphere for viewport focus.
bool windZoneBounds(const wind::Zone& zone,camera::Vec3& center,float& radius);
bool windAxisParameter(const camera::Ray& ray,const camera::Vec3& anchor,
                       const camera::Vec3& axis,float& t);

LineSet buildWindFlag(const camera::Vec3& baseDirection, float lengthUnits,
                      float seconds, float strength, uint32_t poleColour,
                      uint32_t clothColour,
                      const camera::Vec3& footPosition = {});

// Wo die Fahne im Testraum steht: an einer Ecke, auf dem Boden.
camera::Vec3 windFlagPosition(const RoomSize& room, float worldScale);

// Die tatsächliche Windrichtung zum Zeitpunkt t — dieselbe Schwankung, die
// auch die Fahne zeigt. Getrennt, damit sie sich prüfen lässt.
camera::Vec3 windDirectionAt(const camera::Vec3& baseDirection, float seconds,
                             float strength);

// Packt eine Farbe. Reihenfolge RGBA, wie beide Renderer sie erwarten.
constexpr uint32_t rgba(int r, int g, int b, int a = 255) {
    return (static_cast<uint32_t>(r & 0xFF)) |
           (static_cast<uint32_t>(g & 0xFF) << 8) |
           (static_cast<uint32_t>(b & 0xFF) << 16) |
           (static_cast<uint32_t>(a & 0xFF) << 24);
}

}  // namespace efx::scene
