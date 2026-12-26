#include "efx/wind.h"
#include "efx/layout.h"
#include "efx/scene.h"
#include "efx/sim.h"
#include "efx/particles.h"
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
    efx::layout::Settings reset;
    reset.gamePath="game";reset.extraGamePaths={"mod"};reset.recentFiles={"test.efx"};
    reset.worldScale=16;reset.themeId="light";reset.roomStyle=3;reset.windGravity=-111;
    reset.windEnabled[1]=true;reset.localWind.emplace_back();reset.windFlagPos[0]=50;
    reset.resetScene();
    if(reset.gamePath!="game"||reset.extraGamePaths.size()!=1||reset.recentFiles.size()!=1||
       reset.worldScale!=16||reset.themeId!="light"||reset.roomStyle!=1||
       !reset.localWind.empty()||reset.windEnabled[0]||reset.windEnabled[1]||reset.windEnabled[2]||
       reset.windGravity!=-800||reset.windFlagPos[0]!=0) {std::fprintf(stderr,"Reset Scene state\n");++failures;}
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
    struct CalmRandom : FixedRandom { float chance() override { return 0; } } calm;
    Zone timed=Zone::cylindrical(c);timed.intermittent=true;timed.calmChance=1;
    timed.calmMin=timed.calmMax=120;timed.maxDelta=0.5f;
    Field mixed;mixed.add(Zone::constant(Vec(10,0,0)));mixed.add(timed);
    mixed.update(calm);mixed.update(calm);mixed.update(calm);
    v=mixed.velocity(&p);near(v.x,10,"constant survives local calm");near(v.z,0,"local calm reaches zero");
    efx::layout::Settings settings;
    settings.windFlagPos[2]=18;settings.windGravity=-400;
    settings.windEnabled[2]=true;
    efx::layout::Settings::LocalWind item;item.name="Fan duct";item.zone=Zone::cylindrical(c);
    item.zone.cylinder.axialEdge=12;item.zone.strengthMin=0.35f;item.zone.strengthMax=0.85f;
    settings.localWind.push_back(item);
    auto restored=efx::layout::Settings::fromIni(settings.toIni());
    near(restored.windFlagPos[2],18,"probe elevation roundtrip");near(restored.windGravity,-400,"gravity roundtrip");
    if(restored.localWind.size()!=1||restored.localWind[0].name!="Fan duct"||!restored.windEnabled[2])++failures;
    else {
        near(restored.localWind[0].zone.cylinder.flow.z,800,"duct flow roundtrip");
        near(restored.localWind[0].zone.cylinder.axialEdge,12,"axial blend roundtrip");
        near(restored.localWind[0].zone.strengthMin,0.35f,"minimum strength roundtrip");
        near(restored.localWind[0].zone.strengthMax,0.85f,"maximum strength roundtrip");
    }
    Zone variable=Zone::cylindrical(c);variable.intermittent=true;variable.calmChance=0;
    variable.strengthMin=0.2f;variable.strengthMax=0.6f;variable.maxDelta=0.2f;
    variable.update(ra);variable.update(ra);variable.update(ra);
    near(variable.strength,0.6f,"random active strength");
    efx::scene::WindPennant flag;
    Field still;
    const auto mesh=flag.advance(still,{0,0,0},-800,1.0f/60,0xffffffffu,0xffffffffu);
    if(mesh.vertices.size()!=288 || mesh.indices.size()!=432) {
        std::fprintf(stderr,"Unexpected pennant mesh size\n"); ++failures;
    }
    else {
        near(mesh.vertices[0].pos[2],0,"pole base");
        near(mesh.vertices[2].pos[2],40,"fixed pole top");
        near(mesh.vertices[0].pos[0],0.65f,"pole radius");
        near(mesh.vertices[32].pos[2]-mesh.vertices[35].pos[2],10,"fabric root width");
        near(mesh.vertices[285].pos[2],0,"fabric length in still air");
    }
    // Check the pinned hoist, inextensible upper edge and steady-wind motion.
    Field steady; steady.add(Zone::constant(Vec(147,0,0)));
    efx::scene::WindPennant moving;
    auto tick=[&](const Field& field) {
        return moving.advance(field,{0,0,0},-800,1.0f/60,0xffffffffu,0xffffffffu);
    };
    for(int i=0;i<240;++i) tick(steady);
    const auto before=tick(steady);
    auto after=before;
    for(int i=0;i<15;++i) after=tick(steady);
    near(after.vertices[32].pos[2],40,"moving hoist top");
    near(after.vertices[35].pos[2],30,"moving hoist bottom");
    float length=0, motion=0;
    for(int i=32;i<288;i+=4) {
        const auto& p=after.vertices[i].pos;
        const auto& q=after.vertices[i+1].pos;
        length+=std::sqrt((p[0]-q[0])*(p[0]-q[0])+(p[1]-q[1])*(p[1]-q[1])+(p[2]-q[2])*(p[2]-q[2]));
        motion+=std::fabs(p[1]-before.vertices[i].pos[1]);
    }
    near(length,40,"inextensible pennant edge");
    if(!(motion>0.01f)) { std::fprintf(stderr,"Steady wind must flutter\n"); ++failures; }
    steady.setFrozen(true);
    const auto frozen=tick(steady);
    for(size_t i=0;i<after.vertices.size();++i)
        for(int j=0;j<3;++j) near(frozen.vertices[i].pos[j],after.vertices[i].pos[j],"frozen pennant");
    Field localOnly; localOnly.add(Zone::local(Vec(-100,-100,-100),Vec(100,100,100),Vec(147,0,0)));
    efx::scene::WindPennant localFlag;
    auto localMesh=mesh;
    for(int i=0;i<240;++i)
        localMesh=localFlag.advance(localOnly,{0,0,0},-800,1.0f/60,0xffffffffu,0xffffffffu);
    if(!(localMesh.vertices[285].pos[0]>10)) {
        std::fprintf(stderr,"Local wind must extend pennant\n"); ++failures;
    }
    // Forecast and path queries must be deterministic under scrubbing.
    Field variableField;variableField.add(Zone(Variable));
    Forecast forecast;forecast.reset(variableField,123);
    const auto late=forecast.velocity(20.0);
    const auto early=forecast.velocity(2.0);
    const auto lateAgain=forecast.velocity(20.0);
    near(late.x,lateAgain.x,"out of order forecast");
    Forecast duplicate;duplicate.reset(variableField,123);
    near(early.y,duplicate.velocity(2.0).y,"forecast seed");
    Field global;global.add(Zone::constant(Vec(100,0,0)));
    forecast.reset(global,1);
    auto lookup=[&](float ms,const efx::camera::Vec3& q){
        Vec at(q.x,q.y,q.z);const auto w=forecast.velocity(ms/1000.0,&at);
        return efx::camera::Vec3{w.x,w.y,w.z};
    };
    auto path=efx::sim::buildWindPath({0,0,0},{10,0,0},{0,0,0},0,1000,{},0,false,0,lookup);
    near(efx::sim::positionOnPath(path,1000).x,110,"constant wind advection");
    auto changing=[](float ms,const efx::camera::Vec3&){return efx::camera::Vec3{ms<500?100.0f:0.0f,0,0};};
    path=efx::sim::buildWindPath({0,0,0},{0,0,0},{0,0,0},0,1000,{},0,false,0,changing);
    near(efx::sim::positionOnPath(path,1000).x,50,"wind changes during life");
    // Local velocity must continue beyond a hard AABB or axial cap.
    const auto noGlobal=[](float,const efx::camera::Vec3&){return efx::camera::Vec3{};};
    const auto localBox=[](float,const efx::camera::Vec3& q){return q.x<50?efx::camera::Vec3{200,0,0}:efx::camera::Vec3{};};
    auto localPath=efx::sim::buildWindPath({0,0,0},{},{},0,1000,{},0,false,0,noGlobal,16384,localBox);
    if(!(efx::sim::positionOnPath(localPath,1000).x>100)) {std::fprintf(stderr,"Local particle stuck at box boundary\n");++failures;}
    Cylinder tubeTest;tubeTest.flow=Vec(0,0,200);tubeTest.height=50;tubeTest.edge=10;tubeTest.axialEdge=10;
    near(tubeTest.velocity(Vec(0,0,5)).z,100,"axial cap blend");
    near(tubeTest.velocity(Vec(95,0,25)).z,100,"uniform axial radial blend");
    near(tubeTest.velocity(Vec(0,0,50)).z,0,"cap zero");
    auto localTube=[&](float,const efx::camera::Vec3& q){const auto w=tubeTest.velocity(Vec(q.x,q.y,q.z));return efx::camera::Vec3{w.x,w.y,w.z};};
    localPath=efx::sim::buildWindPath({0,0,20},{},{},0,1000,{},0,false,0,noGlobal,16384,localTube);
    if(!(efx::sim::positionOnPath(localPath,1000).z>80)) {std::fprintf(stderr,"Local particle stuck at cylinder cap\n");++failures;}
    const auto planes=efx::sim::roomPlanes(50,50,-100,100);
    path=efx::sim::buildWindPath({0,0,0},{0,0,0},{0,0,0},0,1000,planes,0,true,0,lookup);
    if(!path.killed)++failures;
    else {near(path.killedMs,500,"wind-driven collision time");near(efx::sim::positionOnPath(path,1000).x,50,"wind-driven collision point");}
    path=efx::sim::buildWindPath({0,0,0},{0,0,0},{0,0,0},0,1000,{},0,false,0,lookup,1);
    if(!path.windLimited)++failures;
    efx::Effect effect;effect.primitives.push_back(efx::Primitive{});
    auto& primitive=effect.primitives.back();
    primitive.type=efx::PrimitiveType::Particle;
    primitive.life=efx::Range::single(1000);
    primitive.shaders.push_back("gfx/misc/test");
    primitive.spawnFlags=efx::kSpawnAffectedByWind;
    primitive.windModifier=efx::Range::single(50);
    efx::particles::System system;
    system.play(effect,123,{}, {},{}, {},false,{}, {},&global,1);
    if(system.live().empty())++failures;
    else near(system.live()[0].positionAt(1000).x,50,"particle 50 percent wind");
    system.play(effect,123);
    if(system.live().empty())++failures;
    else near(system.live()[0].positionAt(1000).x,0,"native preview unchanged");
    primitive.windModifier=efx::Range::single(100);
    primitive.flags=efx::kFlagApplyPhysics|efx::kFlagKillOnImpact;
    system.play(effect,123,{}, {},{},planes,false,{}, {},&global,1);
    if(system.live().empty()||!system.live()[0].path.killed)++failures;
    else near(system.live()[0].deathMs,500,"particle wind collision lifetime");
    primitive.spawnFlags=0;
    system.play(effect,123,{}, {},{}, {},false,{}, {},&global,1);
    if(system.live().empty())++failures;
    else near(system.live()[0].positionAt(1000).x,0,"wind flag required");
    // Graphical controls use the same world geometry as field evaluation.
    Zone box=Zone::local(Vec(-10,-20,0),Vec(10,20,30),Vec(0,100,0));
    const auto handles=efx::scene::windZoneHandles(box);
    if(handles.size()!=7)++failures;
    else {near(handles[0].point.z,15,"box center");near(handles[1].point.x,-10,"box min face");}
    efx::scene::resizeWindZone(box,1,100);
    near(box.minimum.x,9,"box bounds cannot invert");
    Zone tube=Zone::cylindrical(c);tube.cylinder.axis=Vec(1,0,0);
    const auto ch=efx::scene::windZoneHandles(tube);
    if(ch.size()!=6)++failures;
    else near(ch[1].point.x,c.height,"rotated cylinder end handle");
    efx::scene::resizeWindZone(tube,8,-1000);
    near(tube.cylinder.radius,1,"minimum radius");
    if(tube.cylinder.core>=tube.cylinder.radius)++failures;
    // Rotation keeps the base, radius and height fixed; the field follows
    // the rotated axis (a native AABB cannot rotate).
    const float height=tube.cylinder.height;
    const auto origin=tube.cylinder.origin;
    if(!efx::scene::rotateWindCylinder(tube,{-height,0,height}))++failures;
    near(tube.cylinder.axis.x,0,"rotated axis x");
    near(tube.cylinder.axis.z,1,"rotated axis z");
    near(tube.cylinder.height,height,"rotation preserves height");
    near(tube.cylinder.radius,1,"rotation preserves radius");
    near(tube.cylinder.origin.x,origin.x,"rotation preserves base x");
    near(tube.cylinder.origin.z,origin.z,"rotation preserves base z");
    if(efx::scene::rotateWindCylinder(tube,{0,0,-height}))++failures;
    if(efx::scene::rotateWindCylinder(box,{1,1,1}))++failures;
    efx::camera::Vec3 center;float radius=0;
    if(!efx::scene::windZoneBounds(tube,center,radius))++failures;
    else {
        near(center.x,origin.x,"cylinder focus x");
        near(center.z,origin.z+height/2,"cylinder focus z");
        near(radius,std::hypot(1.0f,height/2),"cylinder focus extent");
    }
    if(!efx::scene::windZoneBounds(box,center,radius))++failures;
    else near(center.z,15,"box focus center");
    if(efx::scene::windZoneBounds(Zone::constant(Vec()),center,radius))++failures;
    float param=0;
    if(!efx::scene::windAxisParameter({{5,-10,0},{0,1,0}},{0,0,0},{1,0,0},param))++failures;
    else near(param,5,"axis picking");
    if(efx::scene::windAxisParameter({{0,0,0},{1,0,0}},{0,0,0},{1,0,0},param))++failures;
    return failures?1:0;
}
