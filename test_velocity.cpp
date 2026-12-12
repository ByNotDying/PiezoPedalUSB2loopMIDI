#include "velocity.hpp"
#include <cassert>
#include <iostream>
#include <vector>

int main() {
    constexpr float threshold=.01f;
    VelocityConfig c;
    assert(peak_velocity(threshold,threshold,c)==15);
    assert(peak_velocity(.02f,threshold,c)<peak_velocity(.1f,threshold,c));
    assert(peak_velocity(1.f,threshold,c)==127);
    auto louder=c; louder.full_db=-24;
    assert(peak_velocity(.05f,threshold,louder)>peak_velocity(.05f,threshold,c));
    auto min1=c; min1.minimum=1;
    assert(peak_velocity(threshold,threshold,min1)==1);
    auto invalid=c; invalid.full_db=-80;
    assert(peak_velocity(.01f,threshold,invalid)==15);
    VelocityTrigger t(48000);
    std::vector<Hit> hits;
    auto feed=[&](float level,int frames){for(int i=0;i<frames;++i){auto hit=t.sample(level,threshold,30,c); if(hit.velocity)hits.push_back(hit);}};
    feed(.001f,1000); assert(hits.empty());
    feed(.012f,1); feed(.1f,10); feed(.002f,132); assert(hits.empty());
    feed(.002f,1); assert(hits.size()==1 && hits[0].peak==.1f);
    feed(.001f,100); feed(.1f,200); assert(hits.size()==1); // ringing
    feed(.001f,2000); feed(.025f,144); assert(hits.size()==2 && hits[1].velocity<hits[0].velocity);
    feed(.025f,3000); assert(hits.size()==2); // sustained pulse
    feed(0,2000); feed(.1f,10); t.discontinuity(); feed(.1f,2000); assert(hits.size()==2);
    feed(0,2000); feed(.4f,144); assert(hits.size()==3 && hits.back().velocity==127);
    // Fixed mode retains original first-sample triggering and selected velocity.
    VelocityTrigger fixed(48000); auto f=c; f.window_ms=0; f.fixed=110;
    assert(fixed.sample(.1f,threshold,30,f).velocity==110);
    // At minimum cooldown, a full 5 ms window ends before the next onset.
    VelocityTrigger fast(48000); auto v=c; v.window_ms=5;
    unsigned count=0;
    for(int i=0;i<240;++i) count += fast.sample(i==0?.2f:0.f,threshold,5,v).velocity!=0;
    assert(count==1);
    for(int i=0;i<240;++i) count += fast.sample(i==0?.05f:0.f,threshold,5,v).velocity!=0;
    assert(count==2);
    std::cout<<"All velocity tests passed.\n";
}
