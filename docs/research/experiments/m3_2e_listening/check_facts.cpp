#include "level_form_m3_probe.h"
#include <cstdio>
#include <cmath>
using namespace cymatica; using namespace cymatica::audio;
static void d(std::uint64_t seed,unsigned i){auto p=drawLevelFormM3Profile(seed);auto r=planLevelFormM3(seed,p);double s=r.phrases[i].startFrame/48000.0;
 double bar=(i>=3&&i<=6)?(r.sectionBoundariesFrames.boundaryAPrime-r.sectionBoundariesFrames.boundaryB)/48000.0/16:r.sectionBoundariesFrames.boundaryB/48000.0/12;
 std::printf("seed %llu phrase %u bar4 at +%.3f\n",(unsigned long long)seed,i,3*bar);
 for(auto&e:r.intentsPerPhrase[i]){double t=e.sampleFrame/48000.0-s;bool c=e.role==MusicRole::Corpo,v=e.role==MusicRole::Vettore; if((c||v)&&t>=3*bar-0.01){double off=e.durationFrames/48000.0; if(!e.durationFrames)for(auto&o:r.noteOffs)if(o.eventId==e.eventId&&o.role==e.role)off=(o.sampleFrame-e.sampleFrame)/48000.0;
  std::printf("  %s lane %d t %.3f midi %d dur %.3f\n",c?"CORPO":"VETTORE",(int)e.lane,t,(int)std::lround(69+12*std::log2(e.pitchHz/440.0)),off);}}}
static const double tb[4]={112,120,126,132};int main(){for(unsigned i:{3u,4u,5u,6u})d(100,i);d(100,9);d(102,9);
 int gen=0,t3=0;double mg=0,mt=9; for(std::uint64_t s=100;s<200;++s){auto p=drawLevelFormM3Profile(s);auto r=planLevelFormM3(s,p);double last=0,du=0;for(auto&e:r.intentsPerPhrase[9])if(e.role==MusicRole::Vettore&&e.sampleFrame/48000.0>=last){last=e.sampleFrame/48000.0;du=e.durationFrames/48000.0;} double beats=du/(60.0/tb[p.tempoPairIndex]); if(p.useAuthoredT3){t3++;mt=std::fmin(mt,beats);}else{gen++;mg=std::fmax(mg,beats);}}
 std::printf("last Vettore note in beats: generator n=%d max %.2f ; T3 n=%d min %.2f\n",gen,mg,t3,mt);}
