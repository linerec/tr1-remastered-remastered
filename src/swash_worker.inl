// One producer. Two immutable pictures for readers, one being filled.
// Only the producer writes the mapped upload memory. Never read it back.
namespace trmod::swash {
namespace {
struct Kick { int x,z; float u,v,power; };
struct Pixel { uint16_t h,y,u,v; };
struct Skin { uint8_t foam,film,damp,weight; };
struct Picture {
    Pixel water[pixels];
    Skin sand[pixels];
    uint8_t bore[pixels];
};
static_assert(sizeof(Pixel)==8 && sizeof(Skin)==4);
struct Worker {
    Grid grid;
    uint8_t* upload;
    Picture pic[3]={};
    std::thread thread;
    bool quit=false,free[3]={true,true,true};
    int current=-1,previous=-1,ready=-1;
    bool layer=false,seen=false;
    float blend=1;
    double clock=-1,owed=0,target=0,times[3]={};
    Sea sea{};
    Kick input[96];
    int count=0;
    Worker(Grid&& g,void* dst):grid(std::move(g)),upload(static_cast<uint8_t*>(dst)) {}
    void run();
    void pack(int slot);
};
std::mutex gate;
std::condition_variable wake;
Worker* live=nullptr;
std::atomic<bool> active{false};

void Worker::pack(int slot) {
    times[slot]=grid.seconds;
    Picture& p=pic[slot];
    const auto& g=grid;
    for (int j=0;j<rows;j++) {
        float edge=std::min(1.f,std::min(j,rows-1-j)*dx/6);
        for (int i=0;i<g.end[j];i++) {
            int k=g.index(i,j),id=j*width+i;
            float h=g.a.h[k];
            float y=g.bed[k]>8 ? g.bottom[k] : g.bed[k]+h;
            p.water[id]={uint16_t(std::min(65535.f,h*6553.5f+.5f)),uint16_t(std::clamp((y+5)*5461.25f+.5f,0.f,65535.f)),
                         uint16_t(32768+g.a.u[k]*5400),uint16_t(32768+g.a.v[k]*5400)};
            float weight=edge*std::min(1.f,(g.end[j]-1-i)*dx/8);
            p.sand[id]={uint8_t(g.a.foam[k]*255+.5f),uint8_t(g.film[k]*255+.5f),
                        uint8_t(g.damp[k]*255+.5f),uint8_t(weight*255+.5f)};
            p.bore[id]=uint8_t(g.bore[k]*255+.5f);
        }
    }
    uint8_t* out=upload+slotBytes*slot;
    std::memcpy(out,p.water,sizeof p.water);
    std::memcpy(out+sizeof p.water,p.sand,sizeof p.sand);
}
void Worker::run() {
    std::unique_lock<std::mutex> lock(gate);
    bool cold=true;
    for (;;) {
        wake.wait(lock,[&] { return quit || owed>=4*dt; });
        if (quit) return;
        Sea now=sea;
        int slot=-1;
        if (ready<0 && owed<.3) for (int i=0;i<3;i++)
            if (free[i] && i!=previous && i!=current) { slot=i; break; }
        Kick kicks[96];
        int n=count;
        std::copy_n(input,n,kicks);
        count=0;
        owed-=4*dt;
        lock.unlock();
        if (cold) {
            grid.fill(now.tide);
            cold=false;
        }
        for (int i=0;i<n;i++) {
            auto& k=kicks[i];
            grid.stir(k.x,k.z,k.u,k.v,k.power);
        }
        for (int i=0;i<4;i++) grid.step(&now);
        if (slot>=0) pack(slot);
        lock.lock();
        if (slot>=0) ready=slot;
    }
}
}
void start(Grid&& grid,void* mapped) {
    stop();
    auto w=std::make_unique<Worker>(std::move(grid),mapped);
    w->thread=std::thread(&Worker::run,w.get());
    std::lock_guard<std::mutex> lock(gate);
    live=w.release();
}
void stop() {
    Worker* w;
    {
        std::lock_guard<std::mutex> lock(gate);
        if (!live) return;
        active=false;
        w=live;
        live=nullptr;
        w->quit=true;
    }
    wake.notify_one();
    w->thread.join();
    delete w;
}
void release(int slot) {
    std::lock_guard<std::mutex> lock(gate);
    if (live) live->free[slot]=true;
}
int frame(double now,Sea sea,bool visible,float& mix) {
    std::lock_guard<std::mutex> lock(gate);
    if (!live) return -1;
    auto& w=*live;
    double elapsed=now-w.clock;
    if (w.clock<0) w.target=w.owed=12; // spin up while the town opens
    else if (visible && elapsed>0) {
        w.owed+=std::min(.25,elapsed);
        w.target+=std::min(.25,elapsed);
    }
    if (!visible) w.count=0;
    w.seen=visible;
    w.clock=now;
    w.sea=sea;
    if (w.owed>=4*dt) wake.notify_one();
    int next=w.ready;
    if (next>=0) {
        w.free[next]=false;
        w.previous=w.current;
        w.current=next;
        w.layer=!w.layer;
        w.ready=-1;
        w.blend=w.previous<0 ? 1.f : 0.f;
    }
    // Show one publication interval behind. Carry the fractional time
    // across pictures, even when 90 Hz is not a multiple of frame rate.
    if (w.previous>=0) {
        double span=w.times[w.current]-w.times[w.previous];
        w.blend=std::clamp(float((w.target-w.times[w.current]-1./45)/span),w.blend,1.f);
    }
    active=w.current>=0;
    mix=!active ? -1.f : w.layer ? w.blend : 1-w.blend;
    return next;
}
namespace {
struct Given { const uint8_t* cells=nullptr; float west=0; };
std::atomic<const Given*> given{nullptr};
std::mutex shove;
Kicked shoved[32]; int shoves=0;
}
void mirror(const void* cells,float where) {
    static Given ring[8]; static int turn=0;         // (a reader has long finished with the eighth before)
    if (!cells) { given=nullptr; return; }
    Given& g=ring[turn=(turn+1)&7]; g.cells=static_cast<const uint8_t*>(cells); g.west=where; given=&g;
}
int kicked(Kicked* to,int most) {
    std::lock_guard<std::mutex> lock(shove);
    int n=std::min(most,shoves); std::copy_n(shoved,n,to); shoves=0; return n;
}
void push(float x,float z,float vx,float vz,float power) {
    if (const Given* g=given.load(); g && x>=g->west && x<g->west+width*cell && z>=0 && z<rows*cell) {
        std::lock_guard<std::mutex> lock(shove);
        if (shoves<32) shoved[shoves++]={x,z,vx,vz,power};
        return;
    }
    if (!active || x<west || x>=west+width*cell || z<0 || z>=rows*cell) return;
    std::lock_guard<std::mutex> lock(gate);
    if (live && live->seen && live->count<96)
        live->input[live->count++]={int((x-west)/cell),int(z/cell),vx,vz,power};
}
Water at(float x,float z) {
    if (const Given* g=given.load()) {
        const uint8_t* const p=g->cells;
        float i=(x-g->west)/cell-.5f,j=z/cell-.5f;
        if (!(i>=0 && j>=0 && i<width-1 && j<rows-1)) return {};
        int k=int(j)*width+int(i); float a=i-int(i),b=j-int(j);
        Water out;
        for (int c=0;c<4;c++) {
            float f=(c&1 ? a : 1-a)*(c&2 ? b : 1-b);
            const uint8_t* q=p+12*size_t(k+(c&1)+(c&2 ? width : 0));
            uint16_t h[4]; std::memcpy(h,q,8);
            out.depth+=f*h[0]/6553.5f; out.surface+=f*(low+metre*(h[1]/5461.25f-5));
            out.vx+=f*(h[2]-32768)/5400; out.vz+=f*(h[3]-32768)/5400;
            out.foam+=f*q[8]/255; out.film+=f*q[9]/255; out.damp+=f*q[10]/255; out.bore+=f*q[11]/255;
        }
        out.valid=true;
        return out;
    }
    if (!active || x<west || x>=west+width*cell || z<0 || z>=rows*cell) return {};
    std::lock_guard<std::mutex> lock(gate);
    if (!live || live->current<0) return {};
    auto& w=*live;
    float i=(x-west)/cell-.5f,j=z/cell-.5f;
    if (i<0 || j<0 || j>=rows-1 || i>=width-1 || i>=std::min(w.grid.end[int(j)],w.grid.end[int(j)+1])-1) return {};
    int k=int(j)*width+int(i);
    float a=i-int(i),b=j-int(j);
    Water out;
    auto sample=[&](const Picture& p,int id,float f) {
        auto& h=p.water[id]; auto& s=p.sand[id];
        out.depth+=f*h.h/6553.5f;
        out.surface+=f*(low+metre*(h.y/5461.25f-5));
        out.vx+=f*(h.u-32768)/5400; out.vz+=f*(h.v-32768)/5400;
        out.foam+=f*s.foam/255; out.film+=f*s.film/255; out.damp+=f*s.damp/255;
        out.bore+=f*p.bore[id]/255;
    };
    auto read4=[&](int id,float f) {
        auto& p=w.pic[id];
        sample(p,k,(1-a)*(1-b)*f); sample(p,k+1,a*(1-b)*f);
        sample(p,k+width,(1-a)*b*f); sample(p,k+width+1,a*b*f);
    };
    read4(w.current,w.blend);
    if (w.previous>=0) read4(w.previous,1-w.blend);
    out.valid=true;
    return out;
}
}
