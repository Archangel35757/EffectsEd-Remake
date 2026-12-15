#pragma once

// Independent implementation of the observed OpenJK SP wind contract.
// No renderer, UI, clock or global random-state dependencies.
namespace efx { namespace wind {

struct Vec {
    float x, y, z;
    Vec(float X = 0, float Y = 0, float Z = 0) : x(X), y(Y), z(Z) {}
};

enum Mode { Constant, Variable, Gusting, LocalConstant, LocalCylinder };
enum TangentialProfile { Rankine, SolidBody };
enum AxialProfile { Uniform, Wall, Center, Hub };
enum HeightProfile { FullHeight, EndFade, BothEnds };

struct Cylinder {
    Vec origin, axis; // base center; axis need not be normalized
    float radius, height, core, hub, edge;
    Vec flow; // tangential, radial (positive outward), axial
    TangentialProfile tangential;
    AxialProfile axial;
    HeightProfile heightProfile;
    Cylinder();
    Vec velocity(const Vec& point) const;
};

// Separate random callbacks preserve SP's distinct chance/range draws.
// The host owns the random state; integer endpoints are inclusive.
struct Random {
    virtual ~Random() {}
    virtual float chance() = 0;
    virtual int integer(int lo, int hi) = 0;
    virtual float real(float lo, float hi) = 0;
};

struct Zone {
    Mode mode;
    Vec minimum, maximum; // strict local bounds
    Vec velocityMin, velocityMax;
    Vec current, target;
    int remaining; // -1 = constant, otherwise legacy update count
    int durationMin, durationMax, calmMin, calmMax;
    float calmChance, maxDelta;
    Cylinder cylinder;
    bool intermittent;
    float strength;
    float strengthMin, strengthMax; // local active target multipliers, [0,1]
    explicit Zone(Mode m = Variable);
    static Zone constant(const Vec& velocity);
    static Zone local(const Vec& mins, const Vec& maxs, const Vec& velocity);
    static Zone cylindrical(const Cylinder& shape);
    bool localZone() const;
    Vec velocityAt(const Vec& point) const;
    void update(Random& rng);
};

class Field {
public:
    enum { Capacity = 12 };
    Field();
    bool add(const Zone& zone);
    void clear(); // preserves freeze state, like the SP clear command
    void setFrozen(bool frozen);
    bool frozen() const;
    int count() const;
    const Zone& zone(int index) const; // index must be in [0,count())
    void update(Random& rng); // exactly one legacy SP update
    void advance(Random& rng, double seconds); // fixed 60 Hz reference updates
    Vec velocity(const Vec* position = 0) const; // true vector sum; null = global
private:
    Zone zones_[Capacity];
    int count_;
    bool frozen_;
    double accumulator_;
};

Vec advection(const Vec& intrinsic, const Vec& windVelocity,
              bool affected, float percentage);

} }
