// Included inside trmap. The plan is rebuilt on level load or a room flip.
// Store runs of real floor sectors, including negative coordinates, rather
// than allocating a texture spanning the distance between arbitrary rooms.
namespace {
bool manor_room(const Room& r) {
    return r.x >= 0 && r.x < 71*kSector && r.z >= 0 && r.z < 67*kSector;
}

constexpr uint32_t kRoadColour=0xffaabcc5;
uint32_t surface(int floor, bool water, bool open) {
    if (water || floor>15) return 0xff235574;
    if (!open) return 0xff657884;
    if (floor<-18) return 0xff6b7375;
    const int shade=std::max(0,std::min(7,(10-floor)/4));
    return 0xff29483f + shade*0x050404;
}

HomePlan make_plan(const std::vector<Room>& rooms) {
    HomePlan p;
    for (const auto& r:rooms) if (!r.twin && r.open && r.z>=100*kSector) p.town=true;
    for (const auto& r:rooms) {
        if (r.twin) continue;
        for (int j=0;j<r.nz;++j) {
            const int z=r.z/kSector+j;
            for (int i=0;i<r.nx;++i) {
                const int k=j+i*r.nz, x=r.x/kSector+i;
                if (r.floor[k]==kWall || r.door[k]>=0 || r.pit[k]!=kNoRoom) continue;
                const auto col=!r.water && r.lane(k) ? kRoadColour : surface(r.floor[k],r.water,r.open || manor_room(r));
                if (p.rows.empty()) {
                    p.west=p.east=x;
                    p.south=p.north=z;
                }
                p.west=std::min(x,p.west);
                p.east=std::max(x+1,p.east);
                p.south=std::min(z,p.south);
                p.north=std::max(z+1,p.north);
                if (!p.rows.empty() && p.rows.back().z==z && p.rows.back().end==x &&
                    p.rows.back().floor==r.floor[k] && p.rows.back().colour==col) ++p.rows.back().end;
                else p.rows.push_back({x,x+1,z,r.floor[k],col});
            }
        }
    }
    // Paint stacked floors from bottom to top regardless of room order.
    // In TR1 larger Y means lower. Holes have already been left open.
    std::stable_sort(p.rows.begin(),p.rows.end(),[](const auto& a,const auto& b) {
        return a.z!=b.z ? a.z<b.z : a.floor>b.floor;
    });
    return p;
}

void draw_plan(const HomePlan& p, const View& v, uint32_t* pix) {
    const double s=v.ppu*kSector, left=v.w*.5-v.cx*v.ppu, top=v.h*.5+v.cz*v.ppu;
    if (s<=0) return;
    auto first=std::lower_bound(p.rows.begin(),p.rows.end(),(top-v.h)/s-1,
        [](const HomePlan::Run& a,double z){return a.z<z;});
    for (auto it=first;it!=p.rows.end() && it->z<=top/s;++it) {
        if (left+it->end*s<=0 || left+it->x*s>=v.w) continue;
        const int x0=std::max(0,int(std::round(left+it->x*s)));
        const int x1=std::min(v.w,int(std::round(left+it->end*s)));
        const int y0=std::max(0,int(std::round(top-(it->z+1)*s)));
        const int y1=std::min(v.h,int(std::round(top-it->z*s)));
        for (int y=y0;y<y1;++y) std::fill(pix+y*v.w+x0,pix+y*v.w+x1,it->colour);
    }
}
} // namespace

void refresh_plan(Level& level) {
    const bool city=level.plan.city;
    if (level.number==0) level.plan=make_plan(level.rooms);
    level.plan.city=city;
}

View overview(const HomePlan& p,int w,int h,int margin) {
    View v;
    v.w=w;
    v.h=h;
    v.cx=(p.west+p.east)*(.5*kSector);
    v.cz=(p.south+p.north)*(.5*kSector);
    v.ppu=std::min(double(std::max(1,w-2*margin))/std::max(1,p.east-p.west),
                   double(std::max(1,h-2*margin))/std::max(1,p.north-p.south))/kSector;
    v.overview=true;
    return v;
}
