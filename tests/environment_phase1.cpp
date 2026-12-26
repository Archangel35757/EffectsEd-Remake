#include "efx/environment.h"
#include "efx/scene_project.h"
#include <cmath>
#include <iostream>
using namespace efx;
int main() {
    int failures=0;
    auto check=[&](bool result,const char* label){if(!result){std::cerr<<label<<'\n';++failures;}};
    environment::Surface s;
    check(!environment::seaStateApplies(s),"terrain no sea state");
    s.material=environment::Material::Water;s.shape=environment::Shape::Ocean;
    environment::normalize(s);
    check(environment::seaStateApplies(s)&&s.motion==environment::Motion::OpenOcean,"water ocean");
    s.motion=environment::Motion::Shoreline;
    environment::normalize(s);
    check(s.motion==environment::Motion::Shoreline,"shoreline preserved");
    s.shape=environment::Shape::Lake;environment::normalize(s);
    check(!environment::seaStateApplies(s)&&s.motion==environment::Motion::Still,"lake");
    s.material=environment::Material::Lava;s.shape=environment::Shape::Ocean;environment::normalize(s);
    check(!environment::seaStateApplies(s),"lava ocean no WMO code");
    s.material=static_cast<environment::Material>(999);s.seaState=99;environment::normalize(s);
    check(s.material==environment::Material::Custom&&s.shape==environment::Shape::Terrain&&s.seaState==9,"invalid inputs");
    check(std::abs(environment::unitsPerKnot(10)-18.00555f)<0.01f,"WARS conversion");
    check(std::abs(environment::unitsPerKnot(16)-27.0055f)<0.02f,"SOF2 conversion");
    check(std::abs(environment::unitsPerKnot(8)-13.5028f)<0.02f,"Radiant conversion");
    auto ref=environment::seaState(5);
    check(environment::windAgreement(25,ref)==environment::Match::Green,"in-band");
    check(environment::windAgreement(20,ref)==environment::Match::Amber,"near-band");
    check(environment::windAgreement(0,ref)==environment::Match::Red,"out of band");
    check(environment::windAgreement(100,environment::seaState(9))==environment::Match::Green,"open end");
    layout::Settings old=layout::Settings::fromIni("terrainMaterial=test/shader\nrenderer=d3d11\nworldScale=16\n");
    check(old.rendererCode=="d3d11"&&old.terrainMaterial=="test/shader"&&old.surface.material==environment::Material::Custom,"legacy settings preserved");
    check(layout::Settings{}.rendererCode=="gl3","OpenGL default");
    project::Scene scene;
    scene.environment.setRoomStyle(3);
    scene.environment.surface={environment::Material::Water,environment::Shape::Ocean,environment::Motion::Shoreline,6};
    scene.environment.worldScale=16;scene.environment.terrainWidth=640;
    scene.environment.gamePath="do not serialize";scene.environment.languageCode="ja";
    scene.effectPath="../effects/a b.efx";
    const auto text=project::writeScene(scene);
    check(text.find("do not serialize")==std::string::npos&&text.find("language=")==std::string::npos,"no application preferences");
    project::Scene loaded;
    check(project::readScene(text+"futureField=ignored\n",loaded),"round trip and unknown field");
    check(loaded.effectPath==scene.effectPath&&loaded.environment.surface.seaState==6&&
          loaded.environment.surface.motion==environment::Motion::Shoreline,"scene surface preserved");
    old.languageCode="de";old.gamePath="original";
    project::applyScene(loaded,old);
    check(old.rendererCode=="d3d11"&&old.languageCode=="de"&&old.gamePath=="original","application prefs preserved");
    check(old.terrainWidth==640&&old.roomStyle==3&&old.worldScale==16,"scene geometry restored");
    check(!project::readScene("not a scene\neffect=a.efx\n",loaded),"reject non scene");
    check(!project::readScene("EFXSCN\neffect=a.efxscn\n",loaded),"reject recursive scene");
    check(!project::readScene("EFXSCN\neffect=a.efx\neffect=b.efx\n",loaded),"reject ambiguous reference");
    auto bodies=efx::scene::defaultCelestialBodies();
    check(bodies[1].enabled&&!bodies[1].hidden&&!bodies[0].enabled&&!bodies[4].enabled,"celestial defaults");
    for(float angle:{0.f,90.f,180.f,270.f,360.f})
        check(std::abs(efx::scene::moonIlluminatedFraction(angle)-(.5f-.5f*std::cos(angle*0.0174532925f)))<.0001f,"moon phase");
    bodies[1].elevation=90;bodies[1].compass=123;bodies[1].size=4;
    check(std::abs(efx::scene::celestialDirection(bodies[1]).z-1)<.0001f,"zenith accepted");
    bodies[4]=bodies[1];bodies[4].phase=0;
    auto visibility=efx::scene::celestialVisibility(bodies);
    check(visibility[1]<.001f&&visibility[4]>.999f,"total solar eclipse by new moon");
    bodies[4].enabled=false;bodies[1].elevation=0;
    visibility=efx::scene::celestialVisibility(bodies);
    check(std::abs(visibility[1]-.5f)<.03f,"half-sun at horizon");
    bodies[1].elevation=-5;
    check(efx::scene::celestialVisibility(bodies)[1]==0,"sun below horizon");
    bodies[1].elevation=45;bodies[0]=bodies[1];
    check(efx::scene::celestialVisibility(bodies)[0]==0,"Sun 1 eclipses Sun 2");
    bodies[0].enabled=false;
    bodies[4]=bodies[1];bodies[4].phase=180;bodies[4].size=1;
    check(efx::scene::celestialVisibility(bodies)[1]>.9f&&efx::scene::celestialVisibility(bodies)[1]<.99f,"partial eclipse");
    bodies[4].compass=-50;bodies[4].phase=270;bodies[4].hidden=true;
    scene.environment.celestial=bodies;
    check(project::readScene(project::writeScene(scene),loaded),"celestial scene round trip");
    check(loaded.environment.celestial[4].enabled&&loaded.environment.celestial[4].hidden&&loaded.environment.celestial[4].phase==270&&loaded.environment.celestial[4].compass==-50,"moon properties persisted");
    auto legacy=layout::Settings::fromIni("sunEnabled=0\ndrawSunDisc=1\nsunDirection=0 0 1\n");
    check(!legacy.celestial[1].enabled&&legacy.celestial[1].hidden&&legacy.celestial[1].elevation==90,"old sun migration");
    legacy.celestial=bodies;legacy.resetScene();
    check(legacy.celestial[1].enabled&&!legacy.celestial[4].enabled,"reset celestial defaults");
    return failures?1:0;
}
