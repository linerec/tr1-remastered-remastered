// Named per-rig clips. Data lives outside the fixed engine animation table.
// See laras_home/posebank.py. A contact tick is a property of the clip.
#pragma once
#include "street_ragdoll.h"
#include <map>
#include <string>
#include <vector>

namespace trmod { namespace poses {
struct Clip {
    int contact = -1;
    bool loop = false;
    std::vector<street::Frame> frames;
    int size() const { return int(frames.size()); }
    const street::Frame& at(int tick) const {
        if (tick <= 0) return frames.front();
        return frames[loop ? tick%size() : (tick < size() ? tick : size()-1)];
    }
    street::Frame sample(float time) const {
        int k = int(time);
        street::Frame f = at(k);
        street::blend(f,at(k),at(k+1),time-k);
        return f;
    }
};

struct Library {
    std::map<std::string,std::map<int,Clip>> clips;
    const Clip* find(int rig, const char* name) const {
        auto group = clips.find(name);
        if (group == clips.end()) return nullptr;
        auto it = group->second.find(rig);
        return it == group->second.end() ? nullptr : &it->second;
    }

    bool read(FILE* f, long pdpBytes) {
        auto get = [f](void* p, size_t n) {return std::fread(p,1,n,f)==n;};
        uint32_t h[3];
        if (!get(h,sizeof(h)) || h[0]!=0x31544f4d || h[1]!=uint32_t(pdpBytes) || !h[2] || h[2]>16384) return false;
        Library tmp;
        unsigned total = 0;
        for (uint32_t j=0; j<h[2]; ++j) {
            struct Record { char name[48]; uint16_t rig,n,count; int16_t contact; uint32_t loop; } r;
            static_assert(sizeof(Record)==60,"MOT1");
            if (!get(&r,sizeof(r)) || !r.name[0] || r.name[47] || r.rig>=256 || !r.n || r.n>27 ||
                !r.count || r.count>4096 || r.loop>1 || r.contact < -1 || r.contact>=r.count ||
                (total+=r.count)>524288 || tmp.find(r.rig,r.name)) return false;
            Clip& clip = tmp.clips[r.name][r.rig];
            clip.loop = r.loop!=0;
            clip.contact = r.contact;
            clip.frames.resize(r.count);
            for (auto& k:clip.frames)
                if (!get(&k,street::bytes(r.n)) || k.n!=r.n) return false;
        }
        if (std::fgetc(f)!=EOF || std::ferror(f)) return false;
        clips.swap(tmp.clips);
        return true;
    }
};
inline Library& bank() {static Library data;return data;}
} } // namespace trmod::poses
