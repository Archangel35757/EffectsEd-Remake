#include "efx/wind.h"
#include <cmath>
#include <cassert>

namespace efx { namespace wind {
namespace {
Vec addVec(const Vec& a, const Vec& b) {
    return Vec(a.x+b.x, a.y+b.y, a.z+b.z);
}
bool inside(const Vec& p, const Vec& a, const Vec& b) {
    return p.x>a.x && p.x<b.x && p.y>a.y && p.y<b.y && p.z>a.z && p.z<b.z;
}
}
Zone::Zone(Mode m) : mode(m), remaining(0), durationMin(1000),
    durationMax(m==Gusting?3000:2000), calmMin(m==Gusting?2000:1000),
    calmMax(m==Gusting?4000:3000), calmChance(m==Gusting?0.5f:0.3f),
    maxDelta(10.0f) {
    const float horizontal = m==Gusting?3000.0f:1500.0f;
    const float vertical = m==Gusting?100.0f:10.0f;
    velocityMin=Vec(-horizontal,-horizontal,-vertical);
    velocityMax=Vec(horizontal,horizontal,vertical);
    if (m==Constant || m==LocalConstant) remaining=-1;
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
void Zone::update(Random& rng) {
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
Field::Field() : count_(0), frozen_(false) {}
bool Field::add(const Zone& z) {
    if (count_==Capacity) return false;
    zones_[count_++]=z;
    return true;
}
void Field::clear() { count_=0; }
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
Vec Field::velocity(const Vec* position) const {
    Vec result;
    // Sum global first, then local, matching the environmental decomposition.
    for (int i=0;i<count_;++i)
        if (zones_[i].mode!=LocalConstant) result=addVec(result,zones_[i].current);
    if (position)
        for (int i=0;i<count_;++i)
            if (zones_[i].mode==LocalConstant &&
                inside(*position,zones_[i].minimum,zones_[i].maximum))
                result=addVec(result,zones_[i].current);
    return result;
}
Vec advection(const Vec& intrinsic,const Vec& windVelocity,bool affected,float percentage) {
    if (!affected || percentage==0) return intrinsic;
    const float fraction=percentage*0.01f;
    return addVec(intrinsic,Vec(windVelocity.x*fraction,windVelocity.y*fraction,
                                windVelocity.z*fraction));
}
} }
