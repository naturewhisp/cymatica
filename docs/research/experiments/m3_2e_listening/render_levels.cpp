#include "level_form_m3_probe.h"
#include <cstdio>
#include <cmath>
using namespace cymatica; using namespace cymatica::audio;
static void show(std::uint64_t seed){
  auto p=drawLevelFormM3Profile(seed); auto r=planLevelFormM3(seed,p);
  std::printf("SEED %llu idx %u tempo %u tonic %u bh %u aA %d aB %d t3 %d disp %u rest %d dur %.3f bB %llu bA %llu end %llu\n",(unsigned long long)seed,levelFormM3ProfileIndex(p),p.tempoPairIndex,p.tonicPairIndex,p.bHarmony,p.auraMotifA,p.auraMotifB,p.useAuthoredT3,p.bDisplacementSteps,p.aPrimePulsoRest,r.durationSeconds,(unsigned long long)r.sectionBoundariesFrames.boundaryB,(unsigned long long)r.sectionBoundariesFrames.boundaryAPrime,(unsigned long long)r.sectionBoundariesFrames.endOfFormFrame);
  for(unsigned i=0;i<10;++i){ std::printf(" ph%u start %.3f V:",i,r.intentsPerPhrase[i].empty()?-1.0:(double)r.phrases[i].startFrame/48000.0);
    for(auto&e:r.intentsPerPhrase[i]) if(e.role==MusicRole::Vettore) std::printf(" %.2f/%d",(double)(e.sampleFrame-r.phrases[i].startFrame)/48000.0,(int)std::lround(69+12*std::log2(e.pitchHz/440.0)));
    std::printf("\n"); }
}
int main(int c,char**v){
  std::uint64_t pick=0;
  for(std::uint64_t s=101;s<200;++s){auto p=drawLevelFormM3Profile(s); if(!p.useAuthoredT3&&p.aPrimePulsoRest){pick=s;break;}}
  show(100); show(pick);
  for(std::uint64_t s:{(std::uint64_t)100,pick}){auto r=cacp::runLevelFormM3Offline(s,v[1],true); std::printf("%s\n",r.toJson().c_str());}
}
