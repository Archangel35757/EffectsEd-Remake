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
    return failures?1:0;
}
