// Small pool of excited resonators in the shared 44.1 kHz mix. There is
// one writer (her tick), one reader (waveOut). No locks on the latter.
struct Sound {
    float hz,drop,grain,level,pan;
    int samples;
};
Sound queue[32];
std::atomic<unsigned> head{0},tail{0};
void noise(Noise what,V p,int material) {
    if (!sound_mod.on) return;
    const unsigned at=head.load(std::memory_order_relaxed);
    if (at-tail.load(std::memory_order_acquire)>=32) return;
    V d=p-s.last;
    float pan=clamp(dot(d,facing(s.yaw+1.5708f))/hi(500,len(d)),-.9f,.9f);
    float gain=sound_volume(false)/(1+len(d)/5200);
    bool metal=material==cityphys::STEEL, timber=material==cityphys::WOOD;
    float hz=metal?1460.f:timber?344.f:645.f;
    if (gear.felt && (what==Bang || what==Bite || what==Thump)) gain*=.26f;
    Sound sound;
    switch (what) {
    case Bang: sound={185,-115,.79f,12000,pan,11300}; break;
    case Whirr:sound={1420,-400,.30f,1210,pan,5700}; break;
    case Clink:sound={2140,-180,.18f,3400,pan,4100}; break;
    case Bite: sound={hz,metal?-33.f:-110.f,metal?.21f:.55f,7800,pan,metal?16800:7200}; break;
    case Creak:sound={182,64,.19f,1790,pan,11000}; break;
    case Winch:sound={737,110,.26f,2070,pan,5950}; break;
    case Whip: sound={622,-495,.73f,3890,pan,9230}; break;
    case Step: sound={hz*.46f,-95,.62f,2800,pan,4500}; break;
    default: sound={hz*.7f,-130,.6f,5700,pan,7500}; break;
    }
    sound.level*=gain;
    queue[at%32]=sound;
    head.store(at+1,std::memory_order_release);
}
void audio(int16_t* out,int frames) {
    struct Voice { Sound a{}; int age=0; float phase=0,filter=0; unsigned random=1; };
    static Voice voices[12];
    static unsigned next=0;
    unsigned r=tail.load(std::memory_order_relaxed),end=head.load(std::memory_order_acquire);
    while (r!=end) {
        voices[next++%12]={queue[r%32],0,0,0,137+r*71};
        ++r;
    }
    tail.store(r,std::memory_order_release);
    for (auto& v:voices) {
        const Sound& a=v.a;
        if (v.age>=a.samples) continue;
        for (int i=0;i<frames && v.age<a.samples;++i,++v.age) {
            v.random=1664525*v.random+1013904223;
            float t=float(v.age)/a.samples, env=(1-t)*(1-t)*lo(1,v.age*.018f);
            float grain=float(v.random>>8)/8388608.f-1;
            v.filter+=.29f*(grain-v.filter);
            v.phase+=(a.hz+a.drop*t)*.00014247586f;
            float ring=.62f*sinf(v.phase)+.21f*sinf(2.13f*v.phase)+.17f*sinf(3.69f*v.phase);
            float sample=a.level*env*((1-a.grain)*ring+a.grain*(.65f*grain+v.filter));
            out[2*i]=int16_t(clamp(out[2*i]+sample*(1-a.pan),-32767,32767));
            out[2*i+1]=int16_t(clamp(out[2*i+1]+sample*(1+a.pan),-32767,32767));
        }
    }
}
