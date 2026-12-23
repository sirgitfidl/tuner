#include "Engine.h"
#include <iostream>
#include <stdexcept>
using namespace spacefx;
int main(){
 for(int sr:{44100,48000,88200,96000,176400,192000}){
  Engine e; auto v=neutral;
  for(int mode=0;mode<5;mode++){
   v=neutral;if(mode){v[Low]=40;v[High]=124;v[Pan]=mode==1?0:-30;}
   if(mode==2)v[Depth]=75;
   if(mode==3)v[SoftBypass]=1;
   if(mode==4)v[Blend]=0;
   e.prepare(sr,v);int delay=e.latency();
   if(sr==88200&&delay!=3072)return 1;
   std::vector<float> l(sr),r(sr);
   for(int j=0;j<sr;j++){l[j]=float(.25*sin(2*Engine::pi*190*j/sr));r[j]=-l[j];}
   auto original=l;
   for(int j=0;j<sr;j+=317)e.process(l.data()+j,r.data()+j,std::min(317,sr-j),v);
   for(int j=delay*3;j<sr-delay;j++){
    if(!std::isfinite(l[j]+r[j]))return 2;
    if(mode!=2&&fabs(l[j]-original[j-delay]*(mode==1?.82:1))>.00002)return 3;
   }
  }
  std::cout<<sr<<" Hz passed\n";
 }
}
