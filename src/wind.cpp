#include "efx/wind.h"
#include <cmath>
#include <algorithm>
#include <cassert>

namespace efx { namespace wind {
namespace {
Vec addVec(const Vec& a, const Vec& b) {
    return Vec(a.x+b.x, a.y+b.y, a.z+b.z);
}
Vec scaled(const Vec& a, float s) { return Vec(a.x*s,a.y*s,a.z*s); }
Vec subtract(const Vec& a, const Vec& b) { return Vec(a.x-b.x,a.y-b.y,a.z-b.z); }
float dot(const Vec& a, const Vec& b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec cross(const Vec& a, const Vec& b) {
    return Vec(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);
}
float clamp01(float x) { return x<0?0:(x>1?1:x); }
float smooth(float x) { x=clamp01(x); return x*x*(3-2*x); }
bool inside(const Vec& p, const Vec& a, const Vec& b) {
    return p.x>a.x && p.x<b.x && p.y>a.y && p.y<b.y && p.z>a.z && p.z<b.z;
}
}
unsigned SeededRandom::next() {
    state_^=state_<<13;state_^=state_>>17;state_^=state_<<5;return state_;
}
float SeededRandom::chance() { return (next()>>8)*(1.0f/16777216.0f); }
int SeededRandom::integer(int lo,int hi) {
    if(hi<=lo)return lo;
    // Durations are nonnegative, and the UI bounds them to an hour.
    const unsigned span=static_cast<unsigned>(hi)-static_cast<unsigned>(lo)+1u;
    return lo+static_cast<int>(span?next()%span:0u);
}
float SeededRandom::real(float lo,float hi) { return lo+(hi-lo)*chance(); }
Cylinder::Cylinder() : axis(0,0,1), radius(100), height(150), core(20), hub(10),
    edge(10), axialEdge(0), flow(500,-100,200), tangential(Rankine), axial(Uniform),
    heightProfile(FullHeight) {}
Vec Cylinder::velocity(const Vec& point) const {
    const float axisLength=std::sqrt(dot(axis,axis));
    if (!(axisLength>0 && radius>0 && height>0)) return Vec();
    const Vec a=scaled(axis,1/axisLength);
    const Vec d=subtract(point,origin);
    const float h=dot(d,a);
    if (!(h>=0 && h<=height)) return Vec();
    const Vec rvec=subtract(d,scaled(a,h));
    const float r=std::sqrt(dot(rvec,rvec));
    if (!(r<radius)) return Vec();
    const float c=core>0 && core<radius?core:radius*0.2f;
    const float u=r/radius;
    const float edgeWidth=edge>0?(edge<radius?edge:radius):0;
    const float wall=edgeWidth>0?smooth((radius-r)/edgeWidth):1;
    float heightWeight=1;
    if (heightProfile==EndFade) heightWeight=1-smooth(h/height);
    if (heightProfile==BothEnds) heightWeight=smooth(2*h/height)*smooth(2*(height-h)/height);
    float rotation=tangential==SolidBody?u:(r<=c?r/c:c/r);
    if (tangential==Rankine && r>c) rotation*=1-smooth((r-c)/(radius-c));

    const float radial=smooth(r/c);
    float axialWeight=1;
    if (axial==Wall) axialWeight=smooth((1-u)*4);
    if (axial==Center) axialWeight=1-smooth(u);
    if (axial==Hub) {
        const float hubRadius=hub>0 && hub<radius?hub:0;
        axialWeight=hubRadius>0?smooth(r/hubRadius):1;
    }
    Vec v=scaled(a,flow.z*axialWeight);
    if (r>1e-6f) {
        const Vec er=scaled(rvec,1/r);
        v=addVec(v,scaled(er,flow.y*radial));
        v=addVec(v,scaled(cross(a,er),flow.x*rotation));
    }
    const float capWidth=std::min(std::max(axialEdge,0.0f),height*0.5f);
    const float caps=capWidth>0?smooth(std::min(h,height-h)/capWidth):1;
    return scaled(v,heightWeight*wall*caps);
}
Zone::Zone(Mode m) : mode(m), remaining(0), durationMin(1000),
    durationMax(m==Gusting?3000:2000), calmMin(m==Gusting?2000:1000),
    calmMax(m==Gusting?4000:3000), calmChance(m==Gusting?0.5f:0.3f),
    maxDelta(10.0f), intermittent(false), strength(1.0f), strengthMin(1.0f), strengthMax(1.0f) {
    const float horizontal = m==Gusting?3000.0f:1500.0f;
    const float vertical = m==Gusting?100.0f:10.0f;
    velocityMin=Vec(-horizontal,-horizontal,-vertical);
    velocityMax=Vec(horizontal,horizontal,vertical);
    if (m==Constant || m==LocalConstant || m==LocalCylinder) remaining=-1;
}
Zone Zone::constant(const Vec& velocity) {
    Zone z(Constant);
    z.current=velocity;
    return z;
}
Zone Zone::local(const Vec& mins,const Vec& maxs,const Vec& velocity) {
    Zone z(LocalConstant);
    z.minimum=mins; z.maximum=maxs; z.current=velocity;
    return z;
}
Zone Zone::cylindrical(const Cylinder& shape) {
    Zone z(LocalCylinder); z.cylinder=shape; z.maxDelta=1.0f/60.0f; return z;
}
bool Zone::localZone() const { return mode==LocalConstant || mode==LocalCylinder; }
Vec Zone::velocityAt(const Vec& point) const {
    if (mode==LocalCylinder) return scaled(cylinder.velocity(point),strength);
    if (mode==LocalConstant && inside(point,minimum,maximum)) return current;
    return Vec();
}
void Zone::update(Random& rng) {
    if (mode==LocalCylinder) {
        if (!intermittent) { strength=1; remaining=-1; return; }
        // All components ramp together; maxDelta is fractional strength per tick.
        if (remaining<=0) {
            const bool calm=rng.chance()<calmChance;
            remaining=calm?rng.integer(calmMin,calmMax):rng.integer(durationMin,durationMax);
            target.x=calm?0:(strengthMin==strengthMax?strengthMin:rng.real(strengthMin,strengthMax));
            return;
        }
        --remaining;
        const float step=maxDelta>0?maxDelta:0;
        const float delta=target.x-strength;
        strength=clamp01(strength+(delta>step?step:(delta< -step?-step:delta)));
        return;
    }
    if (remaining<0) return;
    if (remaining==0) {
        if (rng.chance()<calmChance) {
            remaining=rng.integer(calmMin,calmMax);
            target=Vec();
        } else {
            remaining=rng.integer(durationMin,durationMax);
            // Explicit ordering matters for reproducible RNG streams.
            target.x=rng.real(velocityMin.x,velocityMax.x);
            target.y=rng.real(velocityMin.y,velocityMax.y);
            target.z=rng.real(velocityMin.z,velocityMax.z);
        }
        return; // original selection tick does not move the current vector
    }
    --remaining;
    Vec delta(target.x-current.x,target.y-current.y,target.z-current.z);
    const float length=std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z);
    if (length>0) {
        const float scale=(length>maxDelta?maxDelta:length)/length;
        current=addVec(current,Vec(delta.x*scale,delta.y*scale,delta.z*scale));
    }
}
Field::Field() : count_(0), frozen_(false), accumulator_(0) {}
bool Field::add(const Zone& z) {
    if (count_==Capacity) return false;
    zones_[count_++]=z;
    return true;
}
void Field::clear() { count_=0; accumulator_=0; }
void Field::setFrozen(bool value) { frozen_=value; }
bool Field::frozen() const { return frozen_; }
int Field::count() const { return count_; }
const Zone& Field::zone(int index) const {
    assert(index>=0 && index<count_);
    return zones_[index];
}
void Field::update(Random& rng) {
    if (frozen_) return;
    for (int i=0;i<count_;++i) zones_[i].update(rng);
}
void Field::advance(Random& rng, double seconds) {
    if (frozen_ || !(seconds>0)) return;
    // Bound catch-up after suspend; do not depend on rendering FPS.
    accumulator_ += seconds>1?1:seconds;
    const double tick=1.0/60.0;
    while (accumulator_+1e-10>=tick) { update(rng); accumulator_-=tick; }
}
Vec Field::velocity(const Vec* position) const {
    Vec result;
    // Sum global first, then local, matching the environmental decomposition.
    for (int i=0;i<count_;++i)
        if (!zones_[i].localZone()) result=addVec(result,zones_[i].current);
    if (position)
        for (int i=0;i<count_;++i)
            if (zones_[i].localZone())
                result=addVec(result,zones_[i].velocityAt(*position));
    return result;
}
Forecast::Forecast() : rng_(1),dynamic_(false),uniform_(true),limited_(false) {}
void Forecast::reset(const Field& field,unsigned state) {
    initial_=field;evolving_=field;rng_=SeededRandom(state);
    frames_.clear();dynamic_=false;uniform_=true;limited_=false;
    for(int i=0;i<field.count();++i) {
        const Zone& z=field.zone(i);
        if(z.localZone())uniform_=false;
        if(!field.frozen()&&(z.mode==Variable||z.mode==Gusting||
                           (z.mode==LocalCylinder&&z.intermittent)))dynamic_=true;
    }
    if(dynamic_)uniform_=false;
    append();
}
void Forecast::append() {
    Frame frame;
    for(int i=0;i<evolving_.count();++i) {
        const Zone& z=evolving_.zone(i);
        frame.state[i]=z.mode==LocalCylinder?Vec(z.strength,0,0):z.current;
    }
    frames_.push_back(frame);
}
bool Forecast::hasLocal() const {
    for(int i=0;i<initial_.count();++i) if(initial_.zone(i).localZone()) return true;
    return false;
}
Vec Forecast::velocity(double seconds,const Vec* position) {
    if(!dynamic_)return initial_.velocity(position);
    const double tick=seconds>0?seconds*60.0:0;
    const int maxTick=216000;
    const int at=tick>=maxTick?maxTick:static_cast<int>(tick);
    if(tick>maxTick)limited_=true;
    while(static_cast<int>(frames_.size())<=at) { evolving_.update(rng_);append(); }
    Vec result;
    const Frame& frame=frames_[at];
    for(int i=0;i<initial_.count();++i) {
        const Zone& z=initial_.zone(i);
        if(!z.localZone())result=addVec(result,frame.state[i]);
        else if(position) {
            if(z.mode==LocalCylinder)result=addVec(result,scaled(z.cylinder.velocity(*position),frame.state[i].x));
            else result=addVec(result,z.velocityAt(*position));
        }
    }
    return result;
}
Vec advection(const Vec& intrinsic,const Vec& windVelocity,bool affected,float percentage) {
    if (!affected || percentage==0) return intrinsic;
    const float fraction=percentage*0.01f;
    return addVec(intrinsic,Vec(windVelocity.x*fraction,windVelocity.y*fraction,
                                windVelocity.z*fraction));
}
} }
