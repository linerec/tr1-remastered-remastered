// One tick at 30 Hz. Depth and speed are game units on the school dial.
#pragma once
#include <cstdint>

namespace trmod::chamber {
enum Phase { Signal, Travel, Ease, Ask, Reply, Out };
enum Sound { Quiet, Inside, Outside, Bang, Fog, Repeat, Question, Answer, Bell, Drowsy };
struct Input {
    float supply=0, vent=0;
    int side=0;
    bool action=false;
};
struct Run {
    int phase=Signal, stop=0, ticks=0, age=0;
    float depth=0, needle=0, spring=0, rate=0, air=0, drain=0, mist=0, back=0;
    int fast=0, ears=0, faults=0, settled=0, taps=0, gap=0, knock=0, palm=0;
    int choice=0, lastSide=0, pressed=1, said=0, left=0, speaking=0, dummy=0;
    int detail=0, slow=0;
    float goal() const;
    int count() const { return stop ? 4 : 1; }
    int lead() const { return (detail+1)%3; }
    void enter(Phase p);
    Sound step(Input k);
    bool valid() const;
};
}
