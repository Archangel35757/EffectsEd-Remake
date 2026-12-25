#pragma once
#include <vector>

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
    float radius, height, core, hub, edge, axialEdge;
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

// Deterministic host RNG, independent of effect spawn randomness.
class SeededRandom : public Random {
public:
    explicit SeededRandom(unsigned seed=1u) : state_(seed?seed:1u) {}
    unsigned state() const { return state_; }
    float chance();
    int integer(int lo,int hi);
    float real(float lo,float hi);
private:
    unsigned state_;
    unsigned next();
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

// Forecast on an effect clock, starting from a live Field snapshot. Compact
// per-tick state history allows arbitrary query order and timeline scrubbing.
// Negative pre-roll time uses the initial field; very long queries are held
// at the one-hour guard, with limited() reported to the editor.
class Forecast {
public:
    Forecast();
    void reset(const Field& field,unsigned rngState);
    Vec velocity(double seconds,const Vec* position=0);
    bool hasLocal() const;
    bool staticUniform() const { return uniform_; }
    bool empty() const { return initial_.count()==0; }
    bool limited() const { return limited_; }
private:
    struct Frame { Vec state[Field::Capacity]; };
    Field initial_, evolving_;
    SeededRandom rng_;
    std::vector<Frame> frames_;
    bool dynamic_, uniform_, limited_;
    void append();
};
Vec advection(const Vec& intrinsic, const Vec& windVelocity,
              bool affected, float percentage);

} }
