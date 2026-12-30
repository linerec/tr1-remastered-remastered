// SHOP in fit_j_counter.py. The price tag pivots about its own foot.
// A sale takes every part bearing the same stock id.
namespace {
struct Sample {
    float p[3];
    uint32_t mesh, tint, part;
    float width, depth;
    char id[16];
};
static_assert(sizeof(Sample)==48);
enum : uint32_t { BoardOnly, Goods, Price, Wheel };

void chandler(const city::File& f,const float* eye,std::vector<city::Moving>& list,std::vector<Box>& boxes) {
    size_t count;
    const auto* rows=f.get<Sample>("SHOP",count);
    for(size_t i=0;i<count;++i){
        const auto& s=rows[i];
        if(std::hypot(s.p[0]-eye[0],s.p[2]-eye[2])>45*kM)continue;
        bool back=false;
        if(s.part==BoardOnly){
            boxes.push_back({s.p[0],s.p[2],1,0,s.width,s.depth,false});
        }else{
            const account::Thing* item=nullptr;
            for(auto& t:account::stock)if(!std::strncmp(t.id,s.id,sizeof s.id))item=&t;
            if(!item || *item->fitted)continue;
            back=s.part==Price && !account::available(*item,account::longLine);
        }
        city::Moving m={};
        std::copy(s.p,s.p+3,m.p);
        m.mesh=s.mesh; m.scale=1; m.tint=s.tint;
        m.q[1]=back?.70710678f:-.70710678f;
        m.q[3]=.70710678f;
        if(s.part==Wheel){
            const float half=account::drumAngle*.5f;
            m.q[0]=.70710678f*std::sin(half);
            m.q[2]=-m.q[0];
            m.q[3]=.70710678f*std::cos(half);
            m.q[1]=-m.q[3];
        }
        list.push_back(m);
    }
}
}
