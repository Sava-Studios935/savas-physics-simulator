#include "phys/presets.h"
#include "phys/sim.h"
#include <cstdio>
#include <cmath>
using namespace phys;
int main(){
  auto list=scenePresets();
  for(size_t i=0;i<list.size();i++){
    Scene s=makeScenePreset((int)i); Simulation sim; sim.load(s);
    for(int k=0;k<240*8;k++) sim.step();
    bool bad=false; double maxr=0,maxv=0,ke=0; int n=0;
    for(int id:sim.ids()){auto*b=sim.state(id); n++;
      if(!std::isfinite(b->pos.x)||!std::isfinite(b->pos.y)||!std::isfinite(b->vel.x)) bad=true;
      maxr=std::fmax(maxr,std::hypot(b->pos.x,b->pos.y)); maxv=std::fmax(maxv,std::hypot(b->vel.x,b->vel.y));}
    std::printf("%2zu %-28s bodies=%3d maxR=%10.3g maxV=%10.3g KE=%10.3g expl=%zu %s\n",i,list[i].name.c_str(),n,maxr,maxv,sim.totalKinetic(),sim.explosions().size(),bad?"**NaN**":"");
  }
}
