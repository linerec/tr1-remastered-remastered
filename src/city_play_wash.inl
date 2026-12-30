// The calendar keeps its Monday and weather rules on the render thread.
// Read a changed list only when that street dressing is rebuilt.
struct Season {
    std::vector<yearplace::Rope> list;
    std::vector<int> index;
    std::atomic<bool> newList{false};
    void read() {
        if (!newList.load()) return;
        std::lock_guard<std::mutex> lock(gate);
        for (int i : index) town.all[i].tread=-1;
        for (const auto& r : list) {
            const V3 mid=(r.a+r.b)*.5f, d=r.b-r.a;
            int id=-1;
            for (int i : index) if (span(mid-town.all[i].p)<1) { id=i; break; }
            if (id<0) {
                float w=length(d);
                if (w<200) continue;
                Place q{Laundry,mid,d.x/w,d.z/w,mix(unsigned(mid.x))};
                q.home=2; q.window=0; q.wide=w;
                id=town.add(q); index.push_back(id);
            }
            town.all[id].tread=1;
        }
        newList=false;
    }
} season;
// One run of the pulley. Only the pegs travel. The weight follows in the vertex pass.
void laundry(const Place& q, float slope, float width, float age, int type=0) {
    const float run = age<3 ? 154*std::sin(5.2f*age)*std::exp(-1.48f*age) : 0;
    const int count = type==1 ? 4 : std::clamp(int(width/485),4,18);
    const float size = (std::min)(1.09f,width/(float(count)*493));
    const float sag = type==2 ? 130.f : type==1 ? 82.f : width*.0095f;
    for (int j=0;j<count;++j) {
        const float x = (float(j)+.5f-float(count)*.5f)*width/float(count)+run*size;
        const float r = 2*x/width;
        const float y = slope*x-sag*(type ? 1-r*r : 1-std::abs(r));
        const float angle = slope+sag/width*(type ? 4*r : r<0 ? -2.f : 2.f);
        if (art.n>=384) return;
        put(Id(SHIRT+j%4),q.at(x,y,0),face(q)*rz(std::atan(angle))*scale(size),0xFFFFFF,.06f,yeargl::LAUNDRY);
        auto& item = art.part[art.n-1];
        item.seed = age; item.loose = j%4==1 ? .72f : 1.1f;
    }
}
void washing_places(const File& f, const Thing* things, size_t count) {
    if (model(f,"grip_ginger_cat_1")<0) return; // older packs have the washing built into the wire
    size_t left;
    auto* name = f.get<char>("PNAM",left);
    for (unsigned m=f.first_prop;left && m<f.first_chunk;++m) {
        size_t len = strnlen(name,left);
        if (len>=left) break;
        bool shop = !std::strcmp(name,"high_washing.97");
        if (shop || !std::strncmp(name,"grip_linen_",11)) {
            const float slope = shop ? 0.f : float(std::atoi(name+11))*.01f;
            for (size_t j=0;j<count;++j) if (things[j].mesh==m) {
                Place q=prop_place(things[j],j,Laundry);
                q.wide *= (shop ? 3.02f : 4.f)*M;
                q.p=q.at(q.wide*.5f,q.wide*.5f*slope,0);
                q.home=shop ? 1 : 0;
                q.window=int(std::lround(slope*100));
                town.add(q);
            }
        }
        name+=len+1; left-=len+1;
    }
}
bool out_to_dry(const Place& q) {
    if (q.home==2) return q.tread>0;
    return !q.home || (g.her.hour>=8 && g.her.hour<18 && g.her.rain<=.08f && g.her.wet<.24f);
}
