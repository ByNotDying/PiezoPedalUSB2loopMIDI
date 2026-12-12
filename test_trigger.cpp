#include "trigger.hpp"
#include <cassert>
#include <iostream>
int main() {
    Trigger t(48000); int hits=0; const float threshold=.01f;
    auto feed=[&](float level, int frames){for(int i=0;i<frames;++i) hits+=t.sample(level,threshold,30);};
    feed(.001f,1000); assert(hits==0); // quiet noise
    feed(.1f,40); assert(hits==1); // attack
    feed(.002f,100); feed(.03f,40); assert(hits==1); // ringing inside dead time
    feed(.001f,2000); feed(.02f,40); assert(hits==2); // next strike
    feed(.02f,2000); assert(hits==2); // held signal is not multiple hits
    feed(0,2000); feed(.011f,1); assert(hits==3); // soft attack just above threshold
    feed(0,2000); feed(.009f,50); assert(hits==3); // below threshold
    t.discontinuity(); feed(.1f,5000); assert(hits==3); // no stale packet trigger
    feed(0,2000); feed(.1f,1); assert(hits==4);
    std::cout << "All trigger detector tests passed.\n";
}
