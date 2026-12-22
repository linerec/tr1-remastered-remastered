// The Home campaign lives in its own session. Neither the F11 override nor
// a change of level ever writes a save slot or a platform achievement.
#pragma once
#include <atomic>

namespace trmod { namespace story {
enum class Exit { none, caves, wall };
struct State {
    std::atomic<bool> cheat{false}, earned{false};
    bool installed=false;
    bool reloading=false, resuming=false;  // same-level Home journal replay
    bool inHome=false, watched=false, suppress=false;
    Exit destination=Exit::none;
    bool (*wallReady)()=nullptr;
    bool (*callFilm)()=nullptr;
    bool unlocked() const {return earned.load() || cheat.load();}
    void reset(bool active){
        inHome=active;
        watched=false;
        destination=Exit::none;
    }
    bool depart(Exit path,bool permission){
        if(!inHome || !permission || destination!=Exit::none || path==Exit::none)return false;
        if(path==Exit::wall && (!unlocked() || !wallReady || !wallReady()))return false;
        destination=path;
        return true;
    }
    Exit returned(int result){
        const Exit path=inHome && result==1 ? destination : Exit::none;
        suppress=path==Exit::caves && watched;
        reset(false);
        return path;
    }
    bool consumeCafe(){
        bool already=suppress;
        suppress=false;
        return already;
    }
};
inline State& state(){static State s;return s;}
} }
