#include "efx/scene.h"

#include "efx/renderer.h"

// Die Szene wird ohne Kopie an den Renderer gereicht. Weicht das Layout ab,
// zeichnet er Muell — und das sieht man nicht als Absturz, sondern als
// seltsame Farben, die man dann in der Effektdatei sucht.
static_assert(sizeof(efx::scene::Vertex) == sizeof(efx::render::Vertex),
              "scene::Vertex und render::Vertex muessen gleich gross sein");
static_assert(offsetof(efx::scene::Vertex, pos) == offsetof(efx::render::Vertex, pos),
              "Feld pos liegt verschieden");
static_assert(offsetof(efx::scene::Vertex, uv) == offsetof(efx::render::Vertex, uv),
              "Feld uv liegt verschieden");
static_assert(offsetof(efx::scene::Vertex, colour) == offsetof(efx::render::Vertex, color),
              "Farbfeld liegt verschieden");

#include <cmath>
#include <algorithm>

namespace efx::scene {
namespace {

// Helligkeit einer gepackten Farbe aendern, Alpha bleibt.
uint32_t shade(uint32_t colour, float factor) {
    auto channel = [&](int shift) {
        int value = static_cast<int>(((colour >> shift) & 0xFF) * factor);
        return value > 255 ? 255 : (value < 0 ? 0 : value);
    };
    return rgba(channel(0), channel(8), channel(16), (colour >> 24) & 0xFF);
}

void addQuad(Mesh& mesh, const camera::Vec3& a, const camera::Vec3& b,
             const camera::Vec3& c, const camera::Vec3& d, uint32_t colour,
             float uvScale) {
    const auto base = static_cast<uint16_t>(mesh.vertices.size());
    const camera::Vec3 corners[4] = {a, b, c, d};
    const float uvs[4][2] = {{0.0f, 0.0f}, {uvScale, 0.0f},
                             {uvScale, uvScale}, {0.0f, uvScale}};
    for (int i = 0; i < 4; ++i) {
        Vertex v{};
        v.pos[0] = corners[i].x;
        v.pos[1] = corners[i].y;
        v.pos[2] = corners[i].z;
        v.uv[0] = uvs[i][0];
        v.uv[1] = uvs[i][1];
        v.colour = colour;
        mesh.vertices.push_back(v);
    }
    const uint16_t order[6] = {0, 1, 2, 0, 2, 3};
    for (uint16_t offset : order) {
        mesh.indices.push_back(static_cast<uint16_t>(base + offset));
    }
}

void addLine(LineSet& lines, const camera::Vec3& from, const camera::Vec3& to,
             uint32_t colour) {
    Vertex a{};
    a.pos[0] = from.x; a.pos[1] = from.y; a.pos[2] = from.z;
    a.colour = colour;
    Vertex b{};
    b.pos[0] = to.x; b.pos[1] = to.y; b.pos[2] = to.z;
    b.colour = colour;
    lines.vertices.push_back(a);
    lines.vertices.push_back(b);
}

}  // namespace

TerrainMesh buildTerrain(const TerrainSettings& settings) {
    TerrainMesh mesh;
    if (!std::isfinite(settings.width) || !std::isfinite(settings.length) ||
        !std::isfinite(settings.elevation) || !std::isfinite(settings.spacing) ||
        settings.width <= 0.0f || settings.length <= 0.0f ||
        settings.spacing <= 0.0f) return mesh;

    const double nxReal = std::ceil(static_cast<double>(settings.width) / settings.spacing);
    const double nyReal = std::ceil(static_cast<double>(settings.length) / settings.spacing);
    if (nxReal >= kMaxTerrainVertices || nyReal >= kMaxTerrainVertices ||
        (nxReal + 1.0) * (nyReal + 1.0) > kMaxTerrainVertices) return mesh;
    const auto nx = static_cast<uint32_t>(nxReal);
    const auto ny = static_cast<uint32_t>(nyReal);
    const uint32_t stride = nx + 1u;
    mesh.vertices.reserve(static_cast<size_t>(stride) * (ny + 1u));
    mesh.indices.reserve(static_cast<size_t>(nx) * ny * 6u);
    for (uint32_t y = 0; y <= ny; ++y) {
        for (uint32_t x = 0; x <= nx; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(nx);
            const float v = static_cast<float>(y) / static_cast<float>(ny);
            TerrainVertex vertex{};
            vertex.pos[0] = (u - 0.5f) * settings.width;
            vertex.pos[1] = (v - 0.5f) * settings.length;
            vertex.pos[2] = settings.elevation;
            vertex.uv[0] = u;
            vertex.uv[1] = v;
            vertex.colour = settings.colour;
            vertex.normal[2] = 1.0f;
            mesh.vertices.push_back(vertex);
        }
    }
    for (uint32_t y = 0; y < ny; ++y) {
        for (uint32_t x = 0; x < nx; ++x) {
            const uint32_t a = y * stride + x;
            const uint32_t b = a + 1u;
            const uint32_t d = a + stride;
            const uint32_t c = d + 1u;
            // Counter-clockwise when viewed from +Z.
            mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
        }
    }
    return mesh;
}

Mesh buildRoom(const RoomSize& size, float worldScale, uint32_t wallColour) {
    (void)worldScale;  // der Raum haengt nicht vom Massstab ab
    return buildRoomLit(size, worldScale, wallColour, RoomStyle::Enclosed, camera::Vec3{},
                        1.0f, false, true);
}

// Die Kanten der Flaechen fuer das Drahtgitter, als Linienpaare.
//
// Zwei aufeinanderfolgende Dreiecke mit gemeinsamer Kante sind ein Viereck
// (so legen die Teilchen ihre Flaechen an: 0,1,2 / 0,2,3 oder 0,1,2 / 2,1,3).
// Gezeichnet werden dessen vier Kanten OHNE die Diagonale — wie das Original,
// das mit GL_QUADS zeichnet. Vorher zeigte efxed das Drahtgitter mit
// Polygonmodus GL_LINE samt Textur: die Kanten eines Teilchens liegen am
// durchsichtigen Rand seines Bildes und blieben unsichtbar, sichtbar war nur
// die Diagonale durch die helle Mitte — "auf der Kante stehende" Striche
// (Video eines Anwenders, 14.11.2026).
void appendWireEdges(const scene::Mesh& mesh, std::vector<scene::Vertex>& out) {
    const auto& index = mesh.indices;
    const auto& vertex = mesh.vertices;
    const size_t count = vertex.size();
    // Deckend in der Farbe der Ecke: additive Teilchen tragen ihre Helligkeit
    // in der Farbe und oft Alpha 0 — die Linie waere sonst unsichtbar.
    const auto push = [&](uint16_t a, uint16_t b) {
        if (a >= count || b >= count) return;
        out.push_back(vertex[a]);
        out.back().colour |= 0xFF000000u;
        out.push_back(vertex[b]);
        out.back().colour |= 0xFF000000u;
    };
    size_t t = 0;
    while (t + 3 <= index.size()) {
        const uint16_t a[3] = {index[t], index[t + 1], index[t + 2]};
        if (t + 6 <= index.size()) {
            const uint16_t b[3] = {index[t + 3], index[t + 4], index[t + 5]};
            uint16_t shared[3] = {0, 0, 0};
            int sharedCount = 0;
            for (uint16_t x : b) {
                if (x == a[0] || x == a[1] || x == a[2]) shared[sharedCount++] = x;
            }
            if (sharedCount == 2) {
                const auto isDiagonal = [&](uint16_t p, uint16_t q) {
                    return (p == shared[0] && q == shared[1]) || (p == shared[1] && q == shared[0]);
                };
                for (int k = 0; k < 3; ++k) {
                    if (!isDiagonal(a[k], a[(k + 1) % 3])) push(a[k], a[(k + 1) % 3]);
                }
                for (int k = 0; k < 3; ++k) {
                    if (!isDiagonal(b[k], b[(k + 1) % 3])) push(b[k], b[(k + 1) % 3]);
                }
                t += 6;
                continue;
            }
        }
        push(a[0], a[1]);
        push(a[1], a[2]);
        push(a[2], a[0]);
        t += 3;
    }
}

int adaptiveGridLevel(float scale, float pixelsPerUnit, int previous) {
    if (!(scale > 0) || !std::isfinite(scale) ||
        !(pixelsPerUnit > 0) || !std::isfinite(pixelsPerUnit)) return 0;
    int level = previous < -3 ? -3 : (previous > 7 ? 7 : previous);
    while (level < 7 && std::ldexp(scale, level) * pixelsPerUnit < 8.0f) ++level;
    while (level > -3 && std::ldexp(scale, level) * pixelsPerUnit > 20.0f) --level;
    return level;
}

GridIntervals roomGridIntervals(float worldScale, bool minors, float pixelsPerUnit,
                                GridIntervals previous) {
    const float major = roomMajorGridSize(worldScale);
    if (!minors || !(pixelsPerUnit > 0) || !std::isfinite(pixelsPerUnit))
        return {major, 0};
    const float steps[] = {major * 0.25f, major * 0.5f, 0};
    int i = 0;
    // The old state is meaningful only for this same major lattice.
    // Different thresholds in each direction avoid flicker at zoom boundaries.
    if (previous.major == major) {
        for (int k = 0; k < 3; ++k) if (previous.minor == steps[k]) i = k;
        while (i < 2 && steps[i] * pixelsPerUnit < 14.0f) ++i;
        while (i > 0 && steps[i-1] * pixelsPerUnit >= 18.0f) --i;
    } else {
        while (i < 2 && steps[i] * pixelsPerUnit < 16.0f) ++i;
    }
    return {major, steps[i]};
}

unsigned visibleGridFaces(const RoomSize& size, const camera::Vec3& eye, bool walls) {
    unsigned result = eye.z > size.floorZ ? GridFloor : 0u;
    if (!walls) return result;
    if (eye.z < size.ceilingZ) result |= GridCeiling;
    if (eye.y > -size.halfY) result |= GridNegY;
    if (eye.y <  size.halfY) result |= GridPosY;
    if (eye.x > -size.halfX) result |= GridNegX;
    if (eye.x <  size.halfX) result |= GridPosX;
    return result;
}

GridColours roomGridColours(uint32_t surfaceColour) {
    const float luma = 0.2126f * (surfaceColour & 255u) +
                       0.7152f * ((surfaceColour >> 8) & 255u) +
                       0.0722f * ((surfaceColour >> 16) & 255u);
    // Muted neutral contrast with distinctly weaker subdivisions. Never
    // choose almost-opaque white even on the darkest material.
    const int level = luma < 115.0f ? 172 : 32;
    return {rgba(level, level, level, 48), rgba(level, level, level, 115),
            rgba(level, level, level, 145)};
}

GridIntervals outdoorGridIntervals(float major, int base, bool minors,
                                   float pixelsPerUnit, GridIntervals previous, float minimumMinor) {
    if (!(major > 0) || !std::isfinite(major) ||
        !(pixelsPerUnit > 0) || !std::isfinite(pixelsPerUnit)) return {};
    base = base == 4 ? 4 : (base == 8 ? 8 : 10);
    // Integer multiples preserve the artist's origin-anchored major lattice.
    float visible = major;
    if (previous.major >= major && previous.major <= major * 65536 &&
        std::isfinite(previous.major)) {
        const float ratio = previous.major / major;
        if (std::fabs(ratio - std::round(ratio)) < 0.001f)
            visible = previous.major;
    }
    while (visible * pixelsPerUnit < 3 && visible < major * 65536) visible *= 2;
    while (visible > major && visible * 0.5f >= major &&
           visible * 0.5f * pixelsPerUnit >= 5) visible *= 0.5f;
    if (!minors || visible > major) return {visible, 0};
    const float steps[] = {major / base, major / (base == 4 ? 2 : (base == 8 ? 4 : 5)),
                           major / 2, 0};
    int i = 0;
    for (int k = 0; k < 4; ++k) if (steps[k] == previous.minor) i = k;
    while (i < 3 && (steps[i] < minimumMinor || steps[i] * pixelsPerUnit < 12)) ++i;
    while (i > 0 && steps[i-1] * pixelsPerUnit >= 12) --i;
    return {visible, steps[i]};
}

LineSet buildReferenceGrid(const RoomSize& size, GridIntervals intervals,
                           uint32_t colour, uint32_t majorColour, uint32_t zeroColour, bool walls, unsigned faces) {
    LineSet lines;
    if (!(intervals.major > 0) || !std::isfinite(intervals.major)) return lines;
    const float cell = intervals.minor > 0 ? intervals.minor : intervals.major;
    if (!(cell > 0) || !std::isfinite(cell)) return lines;
    const float hx = walls ? size.halfX : size.groundHalfX;
    const float hy = walls ? size.halfY : size.groundHalfY;
    // Ein Hauch ueber den Flaechen, sonst streiten Linie und Flaeche um
    // dieselben Tiefenwerte und es flackert.
    const float lift = 0.05f;
    const float z0 = size.floorZ + lift;
    const float z1 = size.ceilingZ - lift;

    const auto lineColour = [&](float coordinate) {
        if (coordinate == 0.0f) return zeroColour;
        const float q = coordinate / intervals.major;
        return std::fabs(q - std::round(q)) < 0.0001f ? majorColour : colour;
    };
    const auto positions = [&](float lo, float hi) {
        std::vector<float> out;
        if (!std::isfinite(lo) || !std::isfinite(hi) || lo > hi ||
            std::fabs(lo / cell) > 1000000.0f || std::fabs(hi / cell) > 1000000.0f)
            return out;
        const int first = static_cast<int>(std::ceil(lo / cell));
        const int last = static_cast<int>(std::floor(hi / cell));
        if (last - first > 200000) return out;
        for (int i = first; i <= last; ++i) out.push_back(static_cast<float>(i) * cell);
        return out;
    };
    const auto xs = positions(-hx, hx);
    const auto ys = positions(-hy, hy);

    // Floor: only the inward-facing side is visible.
    if (faces & GridFloor) {
    for (float x : xs) addLine(lines, {x, -hy, z0}, {x, hy, z0}, lineColour(x));
    for (float y : ys) addLine(lines, {-hx, y, z0}, {hx, y, z0}, lineColour(y));
    }
    if (!walls) return lines;

    const auto zs = positions(size.floorZ, size.ceilingZ);

    // Ceiling
    if (faces & GridCeiling) {
    for (float x : xs) addLine(lines, {x, -hy, z1}, {x, hy, z1}, lineColour(x));
    for (float y : ys) addLine(lines, {-hx, y, z1}, {hx, y, z1}, lineColour(y));
    }
    // Wand vorn und hinten (y = -hy, +hy)
    for (const float wy : {-hy + lift, hy - lift}) {
        if (!(faces & (wy < 0 ? GridNegY : GridPosY))) continue;
        for (float x : xs) addLine(lines, {x, wy, size.floorZ}, {x, wy, size.ceilingZ}, lineColour(x));
        for (float z : zs) addLine(lines, {-hx, wy, z}, {hx, wy, z}, lineColour(z));
    }
    // Waende links und rechts (x = -hx, +hx)
    for (const float wx : {-hx + lift, hx - lift}) {
        if (!(faces & (wx < 0 ? GridNegX : GridPosX))) continue;
        for (float y : ys) addLine(lines, {wx, y, size.floorZ}, {wx, y, size.ceilingZ}, lineColour(y));
        for (float z : zs) addLine(lines, {wx, -hy, z}, {wx, hy, z}, lineColour(z));
    }
    return lines;
}

// Preserve the former one-level API for existing callers and fixtures.
LineSet buildGrid(const RoomSize& size, float worldScale, uint32_t colour,
                  uint32_t majorColour, bool walls, int level) {
    if (!(worldScale > 0) || !std::isfinite(worldScale)) return {};
    level = level < -3 ? -3 : (level > 7 ? 7 : level);
    const float cell = std::ldexp(worldScale, level);
    return buildReferenceGrid(size, {cell, 0}, colour, colour, majorColour, walls);
}

LineSet buildAxes(float lengthUnits, uint32_t x, uint32_t y, uint32_t z) {
    LineSet lines;
    addLine(lines, {0.0f, 0.0f, 0.0f}, {lengthUnits, 0.0f, 0.0f}, x);
    addLine(lines, {0.0f, 0.0f, 0.0f}, {0.0f, lengthUnits, 0.0f}, y);
    addLine(lines, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, lengthUnits}, z);
    return lines;
}

WindPennant::WindPennant() : phase_(0), accumulator_(0), initialized_(false) {}
Mesh WindPennant::advance(const wind::Field& field, const camera::Vec3& foot,
                             float gravity,float seconds,uint32_t poleColour,uint32_t clothColour,
                             float worldScale) {
    const camera::Vec3 top=foot+camera::Vec3{0,0,40};
    constexpr int n=Segments;
    constexpr float segment=40.0f/n, tau=6.28318530718f, dt=1.0f/120;
    const float unitsPerMph=std::max(1.0f,worldScale)*1.46666667f;
    if (!initialized_) {
        for (int i=0;i<=n;++i) {
            nodes_[i]=base_[i]=top+camera::Vec3{0,0,-segment*i};
            air_[i]={};
        }
        lastFoot_=foot; initialized_=true; accumulator_=0;
    }
    // Moving the probe translates the pinned cloth, even while frozen.
    const auto shift=foot-lastFoot_;
    for(int i=0;i<=n;++i) { nodes_[i]=nodes_[i]+shift; base_[i]=base_[i]+shift; }
    lastFoot_=foot;
    if (!field.frozen()) accumulator_+=std::clamp(seconds,0.0f,0.1f);
    while (!field.frozen() && accumulator_>=dt) {
        accumulator_-=dt;
        float mean=0;
        for(int i=0;i<=n;++i) {
            const auto p=nodes_[i]; const wind::Vec at(p.x,p.y,p.z);
            const auto w=field.velocity(&at);
            air_[i]=air_[i]+(camera::Vec3{w.x,w.y,w.z}-air_[i])*(1-std::exp(-dt*12));
            mean+=camera::length(air_[i])/unitsPerMph;
        }
        mean/=n+1;
        // Integrate phase, never multiply the current speed by absolute time.
        phase_=std::fmod(phase_+tau*(0.25f+2.75f*(1-std::exp(-mean/24.0f)))*dt,tau);
        camera::Vec3 oldBase[n+1];
        for(int i=0;i<=n;++i) oldBase[i]=base_[i];
        nodes_[0]=base_[0]=top;
        float spatial=0;
        camera::Vec3 previousOffset{};
        for(int i=1;i<=n;++i) {
            const auto air=(air_[i-1]+air_[i])*0.5f;
            const float speed=camera::length(air);
            const float mph=speed/unitsPerMph;
            // Smoothly align each inextensible segment with local drag and gravity.
            const auto force=air*(speed*0.035f)+camera::Vec3{0,0,gravity};
            auto target=camera::length(force)>1e-5f?camera::normalise(force):camera::Vec3{0,0,-1};
            auto old=oldBase[i]-oldBase[i-1];
            if(camera::length(old)<1e-5f) old=target;
            auto direction=camera::normalise(camera::normalise(old)*0.90f+target*0.10f);
            if(camera::length(direction)<1e-5f) direction=target;
            base_[i]=base_[i-1]+direction*segment;
            spatial+=tau*(0.65f+2.0f*(1-std::exp(-mph/25.0f)))/n;
            const float u=float(i)/n;
            // Tail amplitude rises with speed and saturates; two traveling waves.
            const float t=std::clamp(mph/5.0f,0.0f,1.0f);
            const float amplitude=t*t*(3-2*t)*(1.4f+3.9f*(1-std::exp(-mph/25.0f)));
            auto side=camera::cross(direction,{0,0,1});
            if(camera::length(side)<1e-4f) side=camera::cross(direction,{1,0,0});
            side=camera::normalise(side);
            const auto vertical=camera::normalise(camera::cross(side,direction));
            const auto offset=side*(amplitude*u*u*u*(0.76f*std::sin(spatial-phase_)+0.24f*std::sin(spatial*1.7f-phase_*2.0f)))+vertical*(amplitude*.20f*u*u*u*std::sin(spatial*1.25f-phase_));
            auto delta=direction*segment+offset-previousOffset;
            if(camera::length(delta)<1e-5f) delta=direction;
            nodes_[i]=nodes_[i-1]+camera::normalise(delta)*segment;
            previousOffset=offset;
        }
    }
    Mesh mesh;
    const float radius=0.65f;
    for(int i=0;i<8;++i) {
        const float a=i*6.2831853f/8, b=(i+1)*6.2831853f/8;
        const camera::Vec3 p{radius*std::cos(a),radius*std::sin(a),0};
        const camera::Vec3 q{radius*std::cos(b),radius*std::sin(b),0};
        addQuad(mesh,foot+p,foot+q,top+q,top+p,poleColour,1);
    }
    // Transport the width direction down the fabric, avoiding flips near vertical tangents.
    camera::Vec3 widths[n+1]; widths[0]={0,0,-1};
    for(int j=1;j<=n;++j){
        const auto tangent=camera::normalise(nodes_[j]-nodes_[j-1]);
        auto d=widths[j-1]-tangent*camera::dot(widths[j-1],tangent);
        const auto down=camera::Vec3{0,0,-1}-tangent*camera::dot({0,0,-1},tangent);
        if(camera::length(down)>.15f) d=d*.80f+camera::normalise(down)*.20f;
        if(camera::length(d)<1e-4f){
            const camera::Vec3 ref=std::fabs(tangent.x)<.8f?camera::Vec3{1,0,0}:camera::Vec3{0,1,0};
            d=ref-tangent*camera::dot(ref,tangent);
        }
        widths[j]=camera::normalise(d);
        if(camera::dot(widths[j],widths[j-1])<0) widths[j]=widths[j]*-1;
    }
    for(int i=0;i<n;++i) {
        const float w0=10.0f*(1-float(i)/n);
        const float w1=10.0f*(1-float(i+1)/n);
        const auto down0=widths[i]*w0, down1=widths[i+1]*w1;
        addQuad(mesh,nodes_[i],nodes_[i+1],nodes_[i+1]+down1,nodes_[i]+down0,clothColour,1);
    }
    return mesh;
}

LineSet buildWindZoneLines(const wind::Zone& z,bool vectors,uint32_t colour,bool bounds) {
    LineSet lines;
    auto cv=[](const wind::Vec& p){return camera::Vec3{p.x,p.y,p.z};};
    auto arrow=[&](const camera::Vec3& p){
        const wind::Vec at(p.x,p.y,p.z); auto v=cv(z.velocityAt(at));
        const float speed=camera::length(v); if(speed<1e-4f)return;
        const auto d=camera::normalise(v); const float len=std::min(20.0f,2+speed*0.015f);
        const auto tip=p+d*len; addLine(lines,p,tip,colour);
        auto side=camera::normalise(camera::cross(d,{0,0,1}));
        if(camera::length(side)<1e-5f)side=camera::normalise(camera::cross(d,{0,1,0}));
        addLine(lines,tip,tip-d*3+side*2,colour); addLine(lines,tip,tip-d*3-side*2,colour);
    };
    if(z.mode==wind::LocalConstant) {
        camera::Vec3 p[8]; for(int i=0;i<8;++i)p[i]={i&1?z.maximum.x:z.minimum.x,i&2?z.maximum.y:z.minimum.y,i&4?z.maximum.z:z.minimum.z};
        if(bounds)for(int i=0;i<8;++i)for(int bit=1;bit<=4;bit*=2)if(!(i&bit))addLine(lines,p[i],p[i|bit],colour);
        if(vectors)for(int x=1;x<=3;++x)for(int y=1;y<=3;++y)for(int h=1;h<=3;++h)
            arrow({z.minimum.x+(z.maximum.x-z.minimum.x)*x/4,z.minimum.y+(z.maximum.y-z.minimum.y)*y/4,z.minimum.z+(z.maximum.z-z.minimum.z)*h/4});
    } else if(z.mode==wind::LocalCylinder) {
        const auto& c=z.cylinder; const auto a=camera::normalise(cv(c.axis));
        if(camera::length(a)<1e-5f || c.radius<=0 || c.height<=0)return lines;
        auto u=camera::cross(a,{0,0,1}); if(camera::length(u)<1e-5f)u=camera::cross(a,{0,1,0});
        u=camera::normalise(u); const auto v=camera::cross(a,u); const auto origin=cv(c.origin);
        auto point=[&](float r,float h,float t){return origin+a*h+(u*std::cos(t)+v*std::sin(t))*r;};
        for(int i=0;i<32;++i) {
            const float t=i*6.2831853f/32, next=(i+1)*6.2831853f/32;
            if(bounds)for(float h: {0.0f,c.height})addLine(lines,point(c.radius,h,t),point(c.radius,h,next),colour);
            if(bounds&&i%8==0)addLine(lines,point(c.radius,0,t),point(c.radius,c.height,t),colour);
            if(vectors && i%4==0)for(int h=1;h<=3;++h)for(int r=1;r<=2;++r)arrow(point(c.radius*r/3,c.height*h/4,t));
        }
    }
    return lines;
}

std::vector<WindHandle> windZoneHandles(const wind::Zone& z) {
    std::vector<WindHandle> handles;
    auto cv=[](const wind::Vec& p){return camera::Vec3{p.x,p.y,p.z};};
    if(z.mode==wind::LocalConstant) {
        const auto lo=cv(z.minimum),hi=cv(z.maximum),mid=(lo+hi)*0.5f;
        handles.push_back({mid,{},0});
        handles.push_back({{lo.x,mid.y,mid.z},{1,0,0},1});
        handles.push_back({{hi.x,mid.y,mid.z},{1,0,0},2});
        handles.push_back({{mid.x,lo.y,mid.z},{0,1,0},3});
        handles.push_back({{mid.x,hi.y,mid.z},{0,1,0},4});
        handles.push_back({{mid.x,mid.y,lo.z},{0,0,1},5});
        handles.push_back({{mid.x,mid.y,hi.z},{0,0,1},6});
    } else if(z.mode==wind::LocalCylinder) {
        const auto& c=z.cylinder;
        const auto a=camera::normalise(cv(c.axis)),base=cv(c.origin);
        if(camera::length(a)<1e-5f)return handles;
        auto u=camera::cross(a,{0,0,1});
        if(camera::length(u)<1e-5f)u=camera::cross(a,{0,1,0});
        u=camera::normalise(u);const auto v=camera::cross(a,u);
        const auto mid=base+a*(c.height*0.5f);
        handles.push_back({mid,{},0});
        handles.push_back({base+a*c.height,a,7});
        for(const auto& r:{u,u*(-1),v,v*(-1)})
            handles.push_back({mid+r*c.radius,r,8});
    }
    return handles;
}
LineSet buildWindHandles(const wind::Zone& zone,float size,uint32_t colour) {
    LineSet lines;
    for(const auto& handle:windZoneHandles(zone)) {
        const float r=handle.kind==0?size*1.5f:size;
        for(const camera::Vec3 axis: {camera::Vec3{r,0,0},camera::Vec3{0,r,0},camera::Vec3{0,0,r}})
            addLine(lines,handle.point-axis,handle.point+axis,colour);
    }
    return lines;
}
bool resizeWindZone(wind::Zone& z,int handle,float delta) {
    if(!std::isfinite(delta))return false;
    delta=std::clamp(delta,-65536.0f,65536.0f);
    if(z.mode==wind::LocalConstant&&handle>=1&&handle<=6) {
        float* lo[]={&z.minimum.x,&z.minimum.y,&z.minimum.z};
        float* hi[]={&z.maximum.x,&z.maximum.y,&z.maximum.z};
        const int axis=(handle-1)/2;
        if(handle%2)*lo[axis]=std::min(*lo[axis]+delta,*hi[axis]-1);
        else *hi[axis]=std::max(*hi[axis]+delta,*lo[axis]+1);
    } else if(z.mode==wind::LocalCylinder&&handle==7) {
        z.cylinder.height=std::clamp(z.cylinder.height+delta,1.0f,65536.0f);
        z.cylinder.axialEdge=std::min(z.cylinder.axialEdge,z.cylinder.height*.5f);
    } else if(z.mode==wind::LocalCylinder&&handle==8){
        auto& c=z.cylinder;c.radius=std::clamp(c.radius+delta,1.0f,65536.0f);
        c.core=std::clamp(c.core,0.01f,c.radius*.999f);
        c.hub=std::min(c.hub,c.radius*.999f);c.edge=std::min(c.edge,c.radius);c.axialEdge=std::min(c.axialEdge,c.height*.5f);
    } else return false;
    return true;
}
bool rotateWindCylinder(wind::Zone& z,const camera::Vec3& delta) {
    if(z.mode!=wind::LocalCylinder)return false;
    auto& c=z.cylinder;
    const auto axis=camera::normalise({c.axis.x,c.axis.y,c.axis.z});
    const auto endpoint=axis*c.height+delta;
    const float length=camera::length(endpoint);
    if(!std::isfinite(length)||length<0.001f||camera::length(axis)<0.001f)return false;
    const auto next=endpoint*(1.0f/length);
    c.axis=wind::Vec(next.x,next.y,next.z);
    return true;
}
bool windZoneBounds(const wind::Zone& z,camera::Vec3& center,float& radius) {
    if(z.mode==wind::LocalConstant){
        const camera::Vec3 lo{z.minimum.x,z.minimum.y,z.minimum.z},
                           hi{z.maximum.x,z.maximum.y,z.maximum.z};
        center=(lo+hi)*0.5f;
        radius=camera::length(hi-lo)*0.5f;
    }else if(z.mode==wind::LocalCylinder){
        const auto& c=z.cylinder;
        const auto axis=camera::normalise({c.axis.x,c.axis.y,c.axis.z});
        if(camera::length(axis)<0.001f)return false;
        center=camera::Vec3{c.origin.x,c.origin.y,c.origin.z}+axis*(c.height*0.5f);
        radius=std::hypot(c.radius,c.height*0.5f);
    }else return false;
    return std::isfinite(radius)&&radius>0&&std::isfinite(center.x)&&
        std::isfinite(center.y)&&std::isfinite(center.z);
}
bool windAxisParameter(const camera::Ray& ray,const camera::Vec3& anchor,
                       const camera::Vec3& axis,float& t) {
    const float d=camera::dot(ray.direction,axis),denom=1-d*d;
    if(denom<0.0025f)return false;
    const auto w=ray.origin-anchor;
    t=(camera::dot(w,axis)-d*camera::dot(w,ray.direction))/denom;
    return std::isfinite(t);
}
camera::Vec3 windDirectionAt(const camera::Vec3& baseDirection, float seconds,
                             float strength) {
    const camera::Vec3 base = camera::normalise(baseDirection);
    if (camera::length(base) < 1e-6f) return {1.0f, 0.0f, 0.0f};

    // Die Richtung schwankt um die Grundrichtung. Zwei Schwingungen mit
    // unrunden Frequenzen, damit sich das Muster nicht sichtbar wiederholt —
    // bei ganzzahligem Verhaeltnis sieht man nach wenigen Sekunden dieselbe
    // Bewegung wieder, und dann wirkt es wie eine Maschine, nicht wie Wind.
    const float swing = 0.35f * strength;
    const float yaw = swing * (std::sin(seconds * 0.7f) +
                               0.4f * std::sin(seconds * 1.9f));
    const float pitch = swing * 0.3f * std::sin(seconds * 1.13f);

    // Um die Hochachse drehen, dann etwas neigen.
    const float c = std::cos(yaw), s = std::sin(yaw);
    camera::Vec3 turned{base.x * c - base.y * s, base.x * s + base.y * c, base.z};
    turned.z += pitch;
    return camera::normalise(turned);
}

camera::Vec3 windFlagPosition(const RoomSize& room, float worldScale) {
    (void)room;
    if (worldScale <= 0.0f) worldScale = 16.0f;

    // In der Mitte, aber nicht IM Ursprung.
    //
    // Zwischenzeitlich stand sie am Rand — weil sie im Ursprung genau dort
    // sitzt, wo der Effekt entsteht, und weil der Ursprung der Zielpunkt der
    // Umlaufkamera ist, wodurch sie beim Drehen mitzugehen scheint.
    //
    // Am Rand ist sie aber schlecht zu sehen und steht bei "Boden und Himmel"
    // im Nichts. Der Kompromiss: in der Mitte, um zwei Fuss versetzt und
    // etwas erhoeht — nah genug, um den Wind am Effekt abzulesen, weit genug,
    // um nicht mitten darin zu stehen.
    const float offset = worldScale * 2.0f;
    return {-offset, -offset, 0.0f};
}

LineSet buildWindFlag(const camera::Vec3& baseDirection, float lengthUnits,
                      float seconds, float strength, uint32_t poleColour,
                      uint32_t clothColour, const camera::Vec3& footPosition) {
    LineSet lines;
    if (lengthUnits <= 0.0f) return lines;

    const camera::Vec3 dir = windDirectionAt(baseDirection, seconds, strength);
    const float poleHeight = lengthUnits * 0.6f;
    const camera::Vec3 top = footPosition + camera::Vec3{0.0f, 0.0f, poleHeight};

    // Der Mast.
    addLine(lines, footPosition, top, poleColour);

    // Das Tuch: eine Kette von Punkten, die vom Mast wegzeigt und dabei
    // wellt. Die Welle wandert nach hinten und wird zur Spitze hin staerker —
    // so bewegt sich ein Wimpel wirklich, das Ende schlaegt am weitesten aus.
    camera::Vec3 side = camera::cross(dir, {0.0f, 0.0f, 1.0f});
    if (camera::length(side) < 1e-5f) side = camera::cross(dir, {0.0f, 1.0f, 0.0f});
    side = camera::normalise(side);

    constexpr int kSegments = 12;
    camera::Vec3 previousUpper = top;
    camera::Vec3 previousLower = top;
    for (int i = 1; i <= kSegments; ++i) {
        const float t = static_cast<float>(i) / kSegments;
        // Welle: Phase wandert mit der Zeit nach hinten, Ausschlag waechst
        // quadratisch zur Spitze.
        const float wave = std::sin(t * 9.0f - seconds * 6.0f) * t * t * 0.28f *
                           strength;
        const camera::Vec3 along = dir * (lengthUnits * t);
        const camera::Vec3 offset = side * (wave * lengthUnits);

        // Zwei Kanten, die zur Spitze hin zusammenlaufen — ein Wimpel, kein
        // Rechteck.
        const float halfWidth = (1.0f - t) * lengthUnits * 0.11f;
        const camera::Vec3 upper =
            top + along + offset + camera::Vec3{0.0f, 0.0f, halfWidth};
        const camera::Vec3 lower =
            top + along + offset - camera::Vec3{0.0f, 0.0f, halfWidth};

        addLine(lines, previousUpper, upper, clothColour);
        addLine(lines, previousLower, lower, clothColour);
        previousUpper = upper;
        previousLower = lower;
    }
    return lines;
}

CelestialBodies defaultCelestialBodies() {
    CelestialBodies result{};
    result[1].enabled = true; result[1].hidden = false;
    result[1].elevation = 59.5f; result[1].compass = -36.87f;
    result[0].compass = 35; result[0].brightness = 0.7f;
    for (int i=2; i<5; ++i) {
        auto& b=result[i];
        b.elevation=25.0f + 12.0f*(i-2); b.compass=80.0f+30.0f*(i-2);
        b.size=3.5f; b.brightness=0.12f; b.glow=0.15f; b.blur=0.025f;
        b.colour[0]=0.86f; b.colour[1]=0.91f; b.colour[2]=1.0f;
    }
    return result;
}
constexpr float celestialRadians=0.0174532925199433f;
camera::Vec3 celestialDirection(const CelestialBody& b) {
    const float e=b.elevation*celestialRadians, a=b.compass*celestialRadians;
    return {std::cos(e)*std::cos(a),std::cos(e)*std::sin(a),std::sin(e)};
}
void normalizeCelestial(CelestialBody& b) {
    auto fix=[](float& x,float lo,float hi,float fallback) {
        x=std::isfinite(x)?std::clamp(x,lo,hi):fallback;
    };
    fix(b.elevation,-30,90,60); fix(b.compass,-180,180,0);
    fix(b.size,0.1f,45,4.4f); fix(b.brightness,0,4,1);
    fix(b.glow,0,2,0.65f); fix(b.blur,0,1,0.12f); fix(b.phase,0,360,180);
    for(auto& x:b.colour) fix(x,0,1,1);
    if(!b.enabled) b.hidden=true;
}
float moonIlluminatedFraction(float phase) {return 0.5f*(1-std::cos(phase*celestialRadians));}
std::array<float,5> celestialVisibility(const CelestialBodies& bodies) {
    std::array<float,5> result{}, cosRadius{};
    std::array<camera::Vec3,5> dirs{};
    for(int i=0;i<5;++i) {
        dirs[i]=celestialDirection(bodies[i]);
        cosRadius[i]=std::cos(bodies[i].size*0.5f*celestialRadians);
    }
    for(int i=0;i<5;++i) {
        if(!bodies[i].enabled) continue;
        const auto d=dirs[i];
        const float radius=bodies[i].size*0.5f*celestialRadians;
        if(bodies[i].elevation<=-bodies[i].size*0.5f) continue;
        bool overlaps=bodies[i].elevation<bodies[i].size*0.5f;
        for(int j=i+1;j<5;++j)
            if(bodies[j].enabled && camera::dot(d,dirs[j])>=std::cos(radius+bodies[j].size*0.5f*celestialRadians)) overlaps=true;
        if(!overlaps) {result[i]=1;continue;}
        const auto right=camera::normalise(camera::cross(std::fabs(d.z)>0.99f?camera::Vec3{0,1,0}:camera::Vec3{0,0,1},d));
        const auto up=camera::cross(d,right);
        int total=0, visible=0;
        // Uniform projected-disc integration; union of all foreground occluders.
        constexpr int n=40;
        for(int y=0;y<n;++y) for(int x=0;x<n;++x) {
            const float u=2*(x+0.5f)/n-1, v=2*(y+0.5f)/n-1;
            if(u*u+v*v>1) continue;
            ++total;
            const float r=std::sin(radius);
            const auto ray=d*std::sqrt(1-r*r*(u*u+v*v))+right*(u*r)+up*(v*r);
            if(ray.z<0) continue;
            bool blocked=false;
            for(int j=i+1;j<5;++j) if(bodies[j].enabled && camera::dot(ray,dirs[j])>=cosRadius[j]) {blocked=true;break;}
            if(!blocked) ++visible;
        }
        result[i]=float(visible)/float(total);
    }
    return result;
}
bool applyCelestialLighting(TerrainMesh& mesh, uint32_t baseColour,
    const CelestialBodies& bodies,const std::array<float,5>& visibility,float ambient,uint8_t alpha) {
    std::array<camera::Vec3,5> dirs{};
    float energy[5][3]{};
    for(int i=0;i<5;++i) {
        dirs[i]=celestialDirection(bodies[i]);
        const float amount=bodies[i].enabled?bodies[i].brightness*visibility[i]*(i>=2?moonIlluminatedFraction(bodies[i].phase):1):0;
        for(int k=0;k<3;++k) energy[i][k]=amount*std::pow(bodies[i].colour[k],2.2f);
    }
    bool changed=false;
    for(auto& v:mesh.vertices) {
        const camera::Vec3 normal={v.normal[0],v.normal[1],v.normal[2]};
        float light[3]={ambient,ambient,ambient};
        for(int i=0;i<5;++i) {
            const float lambert=std::max(0.0f,camera::dot(normal,dirs[i]));
            for(int k=0;k<3;++k) light[k]+=energy[i][k]*lambert*(1-ambient);
        }
        uint32_t col=uint32_t(alpha)<<24;
        for(int k=0;k<3;++k) {
            float base=float((baseColour>>(8*k))&255)/255;
            col|=uint32_t(std::clamp(base*std::pow(std::max(0.0f,light[k]),1/2.2f),0.0f,1.0f)*255+0.5f)<<(8*k);
        }
        if(v.colour!=col) {v.colour=col;changed=true;}
    }
    return changed;
}

float sunLambert(const camera::Vec3& normal, const camera::Vec3& sunDirection,
                 float ambient) {
    const camera::Vec3 toSun = camera::normalise(sunDirection);
    if (camera::length(toSun) < 1e-6f) return 1.0f;

    // Lambert, unten abgeschnitten. Der Grundanteil verhindert schwarze
    // Flaechen: im Spiel gibt es immer Streulicht, und eine schwarze Wand
    // verraet nichts ueber den Effekt davor.
    const float facing = camera::dot(camera::normalise(normal), toSun);
    const float lit = facing > 0.0f ? facing : 0.0f;
    const float clampedAmbient = ambient < 0.0f ? 0.0f : (ambient > 1.0f ? 1.0f
                                                                         : ambient);
    return clampedAmbient + (1.0f - clampedAmbient) * lit;
}

bool applyTerrainLighting(TerrainMesh& mesh, uint32_t baseColour,
                          const camera::Vec3& sunDirection, float ambient,
                          bool sunEnabled, uint8_t alpha) {
    bool changed = false;
    for (auto& vertex : mesh.vertices) {
        const float light = sunEnabled ? sunLambert(
            {vertex.normal[0], vertex.normal[1], vertex.normal[2]}, sunDirection, ambient) : 1.0f;
        const auto channel = [&](int shift) {
            return static_cast<uint32_t>(((baseColour >> shift) & 255u) * light + 0.5f);
        };
        const uint32_t colour = channel(0) | (channel(8) << 8) | (channel(16) << 16) |
                                (static_cast<uint32_t>(alpha) << 24);
        if (vertex.colour != colour) { vertex.colour = colour; changed = true; }
    }
    return changed;
}

Mesh buildRoomLit(const RoomSize& size, float worldScale, uint32_t wallColour,
                  RoomStyle style, const camera::Vec3& sunDirection, float ambient,
                  bool sunEnabled, bool includeWalls) {
    Mesh mesh;
    if (style == RoomStyle::None || style == RoomStyle::TerrainSky) return mesh;
    (void)worldScale;  // der Raum haengt nicht vom Massstab ab (gemessen)

    // Legacy preview is deliberately independent of the outdoor solar state.
    // Keep dynamic .efx lights in the renderer, not in this baked neutral fill.
    (void)sunDirection; (void)ambient; (void)sunEnabled;
    auto shadeFor = [&](const camera::Vec3&, float factor) {
        return shade(wallColour, factor);
    };
    // Jede Flaeche traegt die Textur 8 x 8 Mal (Texturkoordinaten -4..+4),
    // egal wie gross sie ist — so macht es das Original.
    constexpr float kRepeats = 8.0f;

    // Ohne Waende (Draw Room aus, oder draussen): eine grosse Bodenflaeche.
    const bool open = !includeWalls || style == RoomStyle::OpenSky;
    const float hx = open ? size.groundHalfX : size.halfX;
    const float hy = open ? size.groundHalfY : size.halfY;
    const float z0 = size.floorZ;
    const float z1 = size.ceilingZ;

    const camera::Vec3 f00{-hx, -hy, z0};
    const camera::Vec3 f10{ hx, -hy, z0};
    const camera::Vec3 f11{ hx,  hy, z0};
    const camera::Vec3 f01{-hx,  hy, z0};
    addQuad(mesh, f00, f10, f11, f01, shadeFor({0, 0, 1}, open ? 0.75f : 0.96f), kRepeats);
    auto mapUV = [&]() {
        for (size_t i=0; i<mesh.vertices.size(); ++i) {
            auto& v=mesh.vertices[i];
            const size_t face=i/4;
            v.uv[0]=(face<4 ? v.pos[0] : v.pos[1])/20.0f;
            v.uv[1]=-(face<2 ? v.pos[1] : v.pos[2])/20.0f;
        }
    };
    if (open) { mapUV(); return mesh; }

    const camera::Vec3 c00{-hx, -hy, z1};
    const camera::Vec3 c10{ hx, -hy, z1};
    const camera::Vec3 c11{ hx,  hy, z1};
    const camera::Vec3 c01{-hx,  hy, z1};
    addQuad(mesh, c00, c01, c11, c10, shadeFor({0, 0, -1}, 0.80f), kRepeats);  // Decke
    addQuad(mesh, f00, c00, c10, f10, shadeFor({0, 1, 0}, 0.92f), kRepeats);   // -Y (vorn)
    addQuad(mesh, f11, c11, c01, f01, shadeFor({0, -1, 0}, 0.92f), kRepeats);  // +Y (hinten)
    addQuad(mesh, f01, c01, c00, f00, shadeFor({1, 0, 0}, 0.86f), kRepeats);   // -X
    addQuad(mesh, f10, c10, c11, f11, shadeFor({-1, 0, 0}, 0.86f), kRepeats);  // +X
    mapUV();
    return mesh;
}

void mapRoomTextureUV(Mesh& mesh, const RoomSize& size, WallTexture kind) {
    const bool tile = kind == WallTexture::Tile;
    const float repeat = tile ? roomTileSize() : kind == WallTexture::Brick ? 80.0f : 640.0f;
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        auto& v = mesh.vertices[i];
        v.uv[0] *= 20.0f / repeat;
        v.uv[1] *= 20.0f / repeat;
        // Room mesh order: floor, ceiling, then four walls. The floor and
        // ceiling Z coordinates are multiples of the major grid (not 80).
        // Anchor vertical Tile seams to the floor, not to world Z=0.
        if (tile && i / 4 >= 2)
            v.uv[1] = -(v.pos[2] - size.floorZ) / repeat;
    }
}

Mesh buildSky(float radiusUnits, const camera::Vec3& sunDirection,
              uint32_t horizonColour, uint32_t zenithColour, uint32_t sunColour) {
    Mesh mesh;
    if (radiusUnits <= 0.0f) return mesh;

    // Black lower hemisphere provides a circular, render-only background.
    // The working mesh remains finite and independent of this dome.
    constexpr int kRings = 8;     // per hemisphere
    constexpr int kSegments = 24; // rundherum
    const camera::Vec3 toSun = camera::normalise(sunDirection);

    auto colourAt = [&](const camera::Vec3& direction) {
        // Hoehe ueber dem Horizont mischt Horizont- und Zenitfarbe.
        const float up = direction.z < 0.0f ? 0.0f : direction.z;
        auto channel = [&](int shift) {
            const float h = static_cast<float>((horizonColour >> shift) & 0xFF);
            const float z = static_cast<float>((zenithColour >> shift) & 0xFF);
            return h + (z - h) * up;
        };
        float r = channel(0), g = channel(8), b = channel(16);

        // Um die Sonne herum aufhellen. Der hohe Exponent macht den Hof eng —
        // sonst leuchtet der halbe Himmel, und man sieht die Richtung nicht.
        if (camera::length(toSun) > 1e-6f) {
            const float towards = camera::dot(direction, toSun);
            if (towards > 0.0f) {
                // Continue the horizon glow below the equator, then gently
                // fade it into the lower atmospheric colour.
                const float below = std::clamp(1.0f + direction.z * 5.0f, 0.0f, 1.0f);
                const float halo = std::pow(towards, 24.0f) * below;
                auto sunChannel = [&](int shift) {
                    return static_cast<float>((sunColour >> shift) & 0xFF);
                };
                r += (sunChannel(0) - r) * halo;
                g += (sunChannel(8) - g) * halo;
                b += (sunChannel(16) - b) * halo;
            }
        }
        auto clamp255 = [](float v) {
            const int i = static_cast<int>(v + 0.5f);
            return i < 0 ? 0 : (i > 255 ? 255 : i);
        };
        return rgba(clamp255(r), clamp255(g), clamp255(b), 255);
    };

    constexpr float kPi = 3.14159265358979323846f;
    for (int ring = -kRings; ring < kRings; ++ring) {
        const float lower = static_cast<float>(ring) / kRings;
        const float upper = static_cast<float>(ring + 1) / kRings;
        // Quadratic spacing toward the equator, on both hemispheres.
        const float lowerAngle = lower * std::fabs(lower) * kPi * 0.5f;
        const float upperAngle = upper * std::fabs(upper) * kPi * 0.5f;

        for (int seg = 0; seg < kSegments; ++seg) {
            const float a0 = static_cast<float>(seg) / kSegments * 2.0f * kPi;
            const float a1 = static_cast<float>(seg + 1) / kSegments * 2.0f * kPi;

            auto point = [&](float angle, float elevation) {
                return camera::Vec3{std::cos(elevation) * std::cos(angle),
                                    std::cos(elevation) * std::sin(angle),
                                    std::sin(elevation)};
            };
            const camera::Vec3 d00 = point(a0, lowerAngle);
            const camera::Vec3 d10 = point(a1, lowerAngle);
            const camera::Vec3 d11 = point(a1, upperAngle);
            const camera::Vec3 d01 = point(a0, upperAngle);

            // Nach innen gewickelt, damit die Aussortierung sie stehen laesst.
            const auto base = static_cast<uint16_t>(mesh.vertices.size());
            const camera::Vec3 corners[4] = {d00, d01, d11, d10};
            for (int i = 0; i < 4; ++i) {
                Vertex v{};
                const camera::Vec3 position = corners[i] * radiusUnits;
                v.pos[0] = position.x;
                v.pos[1] = position.y;
                v.pos[2] = position.z;
                v.uv[0] = 0.0f;
                v.uv[1] = 0.0f;
                v.colour = ring < 0 ? rgba(0, 0, 0) : colourAt(corners[i]);
                mesh.vertices.push_back(v);
            }
            for (uint16_t offset : {uint16_t{0}, uint16_t{1}, uint16_t{2},
                                    uint16_t{0}, uint16_t{2}, uint16_t{3}}) {
                mesh.indices.push_back(static_cast<uint16_t>(base + offset));
            }
        }
    }
    return mesh;
}

Mesh buildSunDisc(const camera::Vec3& sunDirection, float radiusUnits,
                  float discSize, uint32_t colour) {
    Mesh mesh;
    const camera::Vec3 toSun = camera::normalise(sunDirection);
    if (camera::length(toSun) < 1e-6f || radiusUnits <= 0.0f || discSize <= 0.0f) {
        return mesh;
    }

    // Etwas innerhalb der Kuppel, sonst streiten Sonne und Himmel um dieselben
    // Tiefenwerte und die Scheibe flackert.
    const camera::Vec3 centre = toSun * (radiusUnits * 0.98f);

    camera::Vec3 right = camera::cross(toSun, {0.0f, 0.0f, 1.0f});
    if (camera::length(right) < 1e-5f) right = camera::cross(toSun, {0.0f, 1.0f, 0.0f});
    right = camera::normalise(right) * discSize;
    const camera::Vec3 up = camera::normalise(camera::cross(right, toSun)) * discSize;

    // A circular disc with concentric alpha-faded rings, shared by both renderers.
    constexpr int segments = 64;
    const auto emit = [&](const camera::Vec3& p, uint32_t c) {
        Vertex v{};
        v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
        v.colour = c;
        mesh.vertices.push_back(v);
    };
    emit(centre, colour);
    const float radii[] = {0.94f, 1.12f, 1.85f, 2.65f};
    const unsigned alpha[] = {255, 245, 48, 0};
    for (int ring = 0; ring < 4; ++ring) {
        const uint32_t c = (colour & 0x00FFFFFFu) |
            (((colour >> 24) * alpha[ring] / 255u) << 24);
        for (int i = 0; i < segments; ++i) {
            const float angle = 6.28318530718f * i / segments;
            emit(centre + (right * std::cos(angle) + up * std::sin(angle)) * radii[ring], c);
        }
    }
    for (int i = 0; i < segments; ++i) {
        const int j = (i + 1) % segments;
        mesh.indices.insert(mesh.indices.end(), {uint16_t(0), uint16_t(1+j), uint16_t(1+i)});
        for (int ring = 0; ring < 3; ++ring) {
            const uint16_t a = uint16_t(1 + ring*segments + i);
            const uint16_t b = uint16_t(1 + ring*segments + j);
            const uint16_t c = uint16_t(a + segments), d = uint16_t(b + segments);
            mesh.indices.insert(mesh.indices.end(), {a,b,c,b,d,c});
        }
    }
    return mesh;
}

namespace {

// Original procedural materials in periodic UV space. No supplied stock or
// game images are embedded. Integer cell coordinates wrap at every octave;
// warped noise and Voronoi sites therefore repeat in both axes, including
// diagonally across the four corners, without mirroring or edge blending.
float valueNoise(int x, int y, unsigned seed) {
    unsigned h = static_cast<unsigned>(x) * 374761393u +
                 static_cast<unsigned>(y) * 668265263u + seed;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
int wrapCell(int x, int period) {
    const int r = x % period;
    return r < 0 ? r + period : r;
}
float smooth01(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x*x*(3.0f-2.0f*x);
}
float mix(float a, float b, float t) { return a + (b-a)*t; }
float smoothRange(float lo, float hi, float x) { return smooth01((x-lo)/(hi-lo)); }
float noise(float u, float v, int cells, unsigned seed) {
    const float fx = u*cells, fy = v*cells;
    const int x = static_cast<int>(std::floor(fx)), y = static_cast<int>(std::floor(fy));
    const float tx = smooth01(fx-x), ty = smooth01(fy-y);
    const int x0 = wrapCell(x,cells), x1 = wrapCell(x+1,cells);
    const int y0 = wrapCell(y,cells), y1 = wrapCell(y+1,cells);
    return mix(mix(valueNoise(x0,y0,seed * 2246822519u),valueNoise(x1,y0,seed * 2246822519u),tx),
               mix(valueNoise(x0,y1,seed * 2246822519u),valueNoise(x1,y1,seed * 2246822519u),tx),ty);
}
float fbm(float u,float v,int cells,unsigned seed) {
    return noise(u,v,cells,seed)*.50f + noise(u,v,cells*2,seed+11)*.27f +
           noise(u,v,cells*4,seed+23)*.15f + noise(u,v,cells*8,seed+37)*.08f;
}
struct MaterialSample { float r,g,b; };
MaterialSample grayscale(float s){ return {s,s,s}; }
MaterialSample materialSample(WallTexture kind,float u,float v,int size,int x,int y) {
    switch(kind) {
        case WallTexture::Brick: {
            // Same 16 courses, 8 bricks per course, half-brick stagger and
            // mortar/brick contrast as the approved version. Wrap the fine
            // mottling; do not replace the brick appearance.
            const int row=static_cast<int>(v*16);
            const float brick=u*8+(row&1?.5f:0.f);
            const float bx=brick-std::floor(brick);
            const float by=v*16-row;
            const float joint=size>=256?2.0f/size:1.0f/size;
            const bool mortar=bx<joint*8||by<joint*16;
            const int period=std::max(1,(size+2)/3);
            const float n=valueNoise(wrapCell(x/3,period),wrapCell(y/3,period),1);
            return grayscale(mortar?.48f:.84f+n*.42f);
        }
        case WallTexture::Tile: {
            // One square tile with a full joint at each wrap boundary.
            const int seam=std::max(1,size/64);
            return grayscale(x<seam||y<seam||x>=size-seam||y>=size-seam?.48f:1.0f);
        }
        case WallTexture::Dirt: {
            // Loose soil, not cracked clay. Fine granules with intermittent
            // tiny stones and broad low-amplitude mineral/organic variation.
            const float mottling=fbm(u,v,12,121);
            const float grit=noise(u,v,400,18);
            const float crumbs=noise(u,v,123,31);
            const float speck=smoothRange(.76f,.93f,crumbs);
            const float s=.94f+.30f*(mottling-.5f)+.46f*(grit-.5f)+.24f*(crumbs-.5f)+speck*.13f;
            return {s*1.02f,s,s*.96f};
        }
        case WallTexture::Stucco: {
            const float patch=fbm(u,v,14,211);
            const float relief=noise(u,v,214,230);
            const float fine=noise(u,v,470,241);
            const float pores=1.0f-smoothRange(.10f,.27f,relief);
            return grayscale(1.02f+.15f*(patch-.5f)+.30f*(relief-.5f)+.25f*(fine-.5f)-.12f*pores);
        }
        case WallTexture::Sand: {
            // Flat beach sand, no repeating directional ripple pattern.
            const float macro=fbm(u,v,11,311);
            const float grains=noise(u,v,480,330);
            const float small=noise(u,v,204,340);
            const float darker=smoothRange(.72f,.95f,grains)*.12f;
            return grayscale(.99f+.12f*(macro-.5f)+.25f*(small-.5f)+.25f*(grains-.5f)-darker);
        }
        case WallTexture::Snow: {
            const float relief=fbm(u,v,20,420);
            const float grain=noise(u,v,400,430);
            const float sparkle=smoothRange(.88f,.99f,grain)*.09f;
            const float s=.97f+.08f*(relief-.5f)+.14f*(grain-.5f)+sparkle;
            return {s*.99f,s,s*1.015f};
        }
        case WallTexture::Ice: {
            // Cloudy frozen surface; no cell-shaped plates or white grout.
            const float cloud=fbm(u,v,11,570);
            const float fine=fbm(u,v,65,590);
            const float frost=smoothRange(.44f,.78f,cloud)*.38f;
            const float s=.88f+.25f*(cloud-.5f)+.14f*(fine-.5f)+frost;
            return {s*.96f,s,s*1.025f};
        }
        case WallTexture::Grass: {
            const float patch=fbm(u,v,15,712);
            const float blades=noise(u,v,410,713);
            const float s=.92f+.33f*(patch-.5f)+.53f*(blades-.5f);
            return grayscale(s);
        }
        case WallTexture::Rock: {
            const float rock=fbm(u,v,19,801);
            const float grain=noise(u,v,280,805);
            const float s=.89f+.75f*(rock-.5f)+.38f*(grain-.5f);
            return grayscale(s);
        }
        case WallTexture::Liquid: {
            // Neutral low-contrast material detail only, not a wave/foam sim.
            const float stirred=fbm(u,v,18,901);
            const float ripple=noise(u,v,64,902);
            return grayscale(.96f+.10f*(stirred-.5f)+.06f*(ripple-.5f));
        }
        default: return grayscale(1.0f);
    }
}
}  // namespace

uint32_t wallColourOf(WallTexture kind) {
    switch (kind) {
        case WallTexture::Tile: return rgba(160, 160, 160);
        case WallTexture::Stucco: return rgba(144, 140, 115);
        case WallTexture::Dirt:   return rgba(128, 84, 55);
        case WallTexture::Brick:  return rgba(129, 96, 73);
        case WallTexture::Ice:    return rgba(130, 168, 204);
        case WallTexture::Sand:   return rgba(220, 188, 150);
        case WallTexture::Snow:   return rgba(240, 246, 255);
        default: break;
    }
    return rgba(255, 255, 255);
}
int wallTextureResolution(WallTexture kind) {
    if (kind == WallTexture::None) return 0;
    return kind == WallTexture::Brick || kind == WallTexture::Tile ? 256 : 1024;
}

std::vector<unsigned char> buildWallTexture(WallTexture kind, int size,
                                            uint32_t baseColour) {
    if (kind == WallTexture::None || static_cast<int>(kind)<0 ||
        static_cast<int>(kind)>static_cast<int>(WallTexture::Liquid) || size<=0 || size>1024) return {};
    std::vector<unsigned char> out(static_cast<size_t>(size)*size*4,255);
    const float baseR=static_cast<float>(baseColour&255u);
    const float baseG=static_cast<float>((baseColour>>8)&255u);
    const float baseB=static_cast<float>((baseColour>>16)&255u);
    const auto byte=[](float v){return static_cast<unsigned char>(std::clamp(v+.5f,0.0f,255.0f));};
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        const float u=(x+.5f)/size, v=(y+.5f)/size;
        const auto sample=materialSample(kind,u,v,size,x,y);
        const size_t at=(static_cast<size_t>(y)*size+x)*4;
        out[at]=byte(baseR*sample.r);
        out[at+1]=byte(baseG*sample.g);
        out[at+2]=byte(baseB*sample.b);
    }
    return out;
}

}  // namespace efx::scene
