// The closed line. One step per control tick. Metres in the current room.
// No engine, files, mixer, clock or drawing calls.
#pragma once
#include <cstdint>

namespace trmod { namespace city { namespace closed {
constexpr int count = 61, hz = 30;
enum Room { Away, High, Walk, Halt, Shed, Storm, Coats, Clerk, Wait, Throat, Bath, Shaft, River, Shelter, Home, Park, Museum, Cable, Pits, Drain, Hypo, Lock };
extern const char* const names[];
Room room(const char* name);
struct Point { float x=0, y=0, z=0; };
struct Mark { Point p; float yaw=0; };
enum Bit : uint32_t {
    Roster=1, Key=2, Gate=4, Table=8, Crane=16, Trolley=32, Filled=64,
    Ticket=128, Loan=256, Green=512, Left=1024, Wheel=2048, Fan=4096,
    ValveA=8192, ValveB=16384, ValveC=32768, Pump=65536, Car=131072, Rang=262144
};
constexpr unsigned valves=ValveA|ValveB|ValveC;
struct Progress {
    uint32_t flags=0, finds=0, holes=0, pass=1, level=0, date=0;
    bool has(unsigned bits) const { return (flags&bits)==bits; }
    bool operator==(const Progress& b) const;
};
struct Record {
    uint32_t magic=0x3734434b, version=1;
    Progress p;
    uint32_t check=0;
    explicit Record(Progress state={});
    bool valid() const;
};
enum Pose { Still, Step, Sit, Seated, Tip, Watch, Bow, Offer, Pointing };
struct Actor {
    Point p;
    float yaw=0, walked=0;
    Pose pose=Still;
};
struct Input {
    Room here=Away;
    Point her;
    float yaw=0, hour=12;
    int today=0;
    bool quiet=false, raised=false;
    // Additional coverage of the real flame, including the next footfall.
    bool (*covers)(Point)=nullptr;
};
struct Cue { const char* name=nullptr; Point p; float gain=0; };
struct Output {
    Room cut=Away;
    int minutes=0;
    const char* text=nullptr;
    Cue cues[4]{};
    int sounds=0;
    bool reward=false;
    void cue(const char* name, Point at, float gain);
};
enum Phase { Waiting, Arriving, Boarding, Guard, Leaving, Gift, Breath, Empty };
// The train on the open line behind the walk and the Halt: every 96 seconds while the service runs. Its picture, its
// sound and the blow of it go by this one clock. x: the middle of its four cars.
inline bool passing(int local,float hour,float& x) {
    const int t=(local+1980)%2880;
    x=(t-180)*.52f;
    return hour>=6 && hour<22 && t<360;
}
struct Story {
    Progress saved;
    Input in;
    Output out;
    Mark wall[count]{}, openFloor[count]{};
    Actor folk[count]{}, guard;
    Phase phase=Waiting;
    int ticks=0, local=0, atDesk=0, train=0, seated=0, failing=0, fadeIn=0, breath=0;
    int until=18*hz, dark=0, outages=0, stuck=0, hint=-1;
    bool longLight=false;
    // Absent RULE preserves the original closed line and its progress file.
    bool staged=false, signalReady=false, parked=false;
    unsigned gates=0;
    float offset=0, doors=0, steps=0;
    Point lamp, approach;
    int guardDoor=0;
    bool showing() const { return phase>=Arriving && phase<=Leaving; }
    bool lit() const;
    float fade() const;
    bool borrowed() const;
    bool can(Room from, Room to) const;
    bool crossing(Room from, Room to, bool forward=true);
    void place();
    void step(const Input& next);
    void use(const char* name, Point at={});
    const char* prompt(const char* name) const;
private:
    void wait();
    void last();
    void hints();
};
int minutes_to_six(float hour);
} } }
