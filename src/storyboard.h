// Optional local still-board review. PCM stereo frames are the master clock.
// A cue's end is exclusive. The score gate is metadata, never master gain.
#pragma once
#include <atomic>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>

namespace trmod { namespace boards {
constexpr int rate=44100, perFrame=rate/30;
struct Header {
    char magic[8];
    int frames, cuts, lines, sheets, width, height;
    wchar_t ko[48],en[48];
};
struct Cue {
    int start, end, panel;
    wchar_t ko[96], en[96];
};
struct Frame {
    unsigned char score, title;
};
static_assert(sizeof(Header)==224 && sizeof(Cue)==396 && sizeof(Frame)==2,"local board layout");
inline bool valid(const Header& h) {
    return !memcmp(h.magic,"TRSB0001",8) && !h.ko[47] && !h.en[47] && h.frames>0 && h.frames<=30*600 &&
        h.cuts>0 && h.cuts<=256 && h.lines>=0 && h.lines<=1024 &&
        h.sheets>0 && h.sheets<=64 && h.width>=32 && h.width<=4096 && h.height>=32 && h.height<=4096 &&
        int64_t(h.sheets)*h.width*h.height<=48000000;
}
inline bool cues(const std::vector<Cue>& list,int frames,int panels) {
    int last=0;
    for(const auto& c:list){
        if(c.start<last || c.end<=c.start || c.end>frames || c.ko[95] || c.en[95])return false;
        if(panels && (c.start!=last || c.panel<0 || c.panel>=panels))return false;
        last=c.end;
    }
    return !panels || last==frames;
}
struct Board {
    Header h{};
    std::vector<Cue> cuts,lines;
    std::vector<Frame> track;
    std::vector<uint32_t> pixels;
    std::vector<int16_t> pcm;
    template<class T> static bool read(FILE* f,std::vector<T>& into,size_t n){
        into.resize(n);
        return !n || fread(into.data(),sizeof(T),n,f)==n;
    }
    bool load(FILE* f) {
        if(!f || fread(&h,sizeof h,1,f)!=1 || !valid(h))return false;
        const int count=h.sheets*h.width*h.height;
        const int samples=h.frames*perFrame;
        const int64_t length=sizeof h+(h.cuts+h.lines)*sizeof(Cue)+h.frames*sizeof(Frame)+
            4ll*(count+samples);
        if(_fseeki64(f,0,SEEK_END) || _ftelli64(f)!=length || _fseeki64(f,sizeof h,SEEK_SET))return false;
        return read(f,cuts,h.cuts) && cues(cuts,h.frames,h.sheets*4) &&
            read(f,lines,h.lines) && cues(lines,h.frames,0) &&
            read(f,track,h.frames) && read(f,pixels,count) && read(f,pcm,samples*2);
    }
    int index(int frame)const {
        for(int i=0;i<h.cuts;++i)if(frame<cuts[i].end)return i;
        return h.cuts-1;
    }
};
// Only the owner can change/free the sample buffer. Never wait on the audio thread.
struct Transport {
    SRWLOCK guard=SRWLOCK_INIT;
    std::atomic<bool> active{false};
    const int16_t* pcm=nullptr;
    int count=0, pos=0;
    std::atomic<int> delivered{0};
    bool paused=false, muted=false;
    ULONGLONG last=0,callback=0;
    struct View { int frame; bool paused, ended; };
    void start(const std::vector<int16_t>& data,bool test){
        AcquireSRWLockExclusive(&guard);
        pcm=data.data(); count=int(data.size()/2); pos=0; paused=false; muted=test; delivered=0;
        last=callback=GetTickCount64();active.store(true);
        ReleaseSRWLockExclusive(&guard);
    }
    void stop(){
        AcquireSRWLockExclusive(&guard);
        active.store(false);pcm=nullptr;paused=true;
        ReleaseSRWLockExclusive(&guard);
    }
    void seek(int frame,bool hold){
        AcquireSRWLockExclusive(&guard);
        pos=(std::min)((std::max)(frame,0),count/perFrame)*perFrame;
        paused=hold;last=callback=GetTickCount64();
        ReleaseSRWLockExclusive(&guard);
    }
    void toggle(){
        AcquireSRWLockExclusive(&guard);
        if(pos==count){pos=0;paused=false;}else paused=!paused;
        last=callback=GetTickCount64();
        ReleaseSRWLockExclusive(&guard);
    }
    View view(){
        AcquireSRWLockExclusive(&guard);
        // If the host has no audio device, keep the review usable without sound.
        const ULONGLONG now=GetTickCount64();
        if(!paused && now-callback>350){
            pos=(std::min)(count,pos+int((now-last)*rate/1000));
            last+=((now-last)*rate/1000)*1000/rate;
            if(pos==count)paused=true;
        }
        const View v{(std::max)(0,(std::min)(pos,count-1)/perFrame),paused,pos==count};
        ReleaseSRWLockExclusive(&guard);
        return v;
    }
    void render(int16_t* out,int n,float volume){
        if(!active.load())return;
        if(!TryAcquireSRWLockExclusive(&guard)){memset(out,0,n*4);return;}
        if(pcm){
            const int take=paused?0:(std::min)(n,count-pos);
            for(int i=0;i<take*2;++i)
                out[i]=muted?0:int16_t(pcm[2*pos+i]*volume);
            if(n>take)memset(out+take*2,0,(n-take)*4);
            delivered+=take;pos+=take;last=callback=GetTickCount64();
            if(pos==count)paused=true;
        }
        ReleaseSRWLockExclusive(&guard);
    }
};
inline Transport& audio(){ static Transport player; return player; }
} }
