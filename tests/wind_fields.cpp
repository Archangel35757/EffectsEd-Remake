#include "efx/wind.h"
#include <cmath>
#include <cstdio>
using namespace efx::wind;
static int failures=0;
static void near(float actual,float expected,const char* message) {
    if (!(std::fabs(actual-expected)<0.01f)) {
        std::fprintf(stderr,"%s: expected %f, got %f\n",message,expected,actual); ++failures;
    }
}
struct FixedRandom : Random {
    float chance() { return 1; }
    int integer(int lo,int) { return lo; }
    float real(float,float hi) { return hi; }
};
int main() {
    Cylinder c; c.flow=Vec(500,-100,200);
    Vec v=c.velocity(Vec(20,0,50));
    near(v.x,-100,"radial inward"); near(v.y,500,"Rankine core peak"); near(v.z,200,"axial");
    v=c.velocity(Vec(10,0,50)); near(v.y,250,"linear core");
    v=c.velocity(Vec(0,0,50)); near(v.x,0,"axis radial"); near(v.y,0,"axis rotation"); near(v.z,200,"axis axial");
    v=c.velocity(Vec(100,0,50)); near(v.z,0,"outside radius");
    v=c.velocity(Vec(0,0,151)); near(v.z,0,"outside height");
    c.axis=Vec(2,0,0); c.flow=Vec(0,0,800);
    v=c.velocity(Vec(50,0,0)); near(v.x,800,"rotated duct axis"); near(v.z,0,"rotated duct axial");
    c.axis=Vec(0,0,1); c.axial=Hub; v=c.velocity(Vec(0,0,50)); near(v.z,0,"fan hub");
    c.axial=Uniform;
    Field f; f.add(Zone::constant(Vec(10,0,0))); f.add(Zone::local(Vec(-2,-2,0),Vec(2,2,100),Vec(0,20,0))); f.add(Zone::cylindrical(c));
    Vec p(0,0,50); v=f.velocity(&p); near(v.x,10,"global"); near(v.y,20,"AABB"); near(v.z,800,"cylinder");
    near(f.velocity().z,0,"no local in global query");
    Field a,b; a.add(Zone(Variable)); b.add(Zone(Variable)); FixedRandom ra,rb;
    for(int i=0;i<60;++i) a.advance(ra,1.0/60);
    for(int i=0;i<20;++i) b.advance(rb,1.0/20);
    near(a.velocity().x,b.velocity().x,"frame independent ticks");
    a.setFrozen(true); v=a.velocity(); a.advance(ra,1); near(a.velocity().x,v.x,"freeze");
    return failures?1:0;
}
