// Included inside trmap. The plan is rebuilt on level load or a room flip.
// Store runs of real floor sectors, including negative coordinates, rather
// than allocating a texture spanning the distance between arbitrary rooms.
namespace {
bool manor_room(const Room& r) {
    return r.x >= 0 && r.x < 71*kSector && r.z >= 0 && r.z < 67*kSector;
}

// Westborough street materials from westborough.py, riverside.py and layby_road.py.
// Only classify existing floors. Raised houses interrupt the road pattern.
// Keep routing and painting on one street classification, independent
// of the palette. Geometry (including missing bridge sectors) comes first.
bool street_cell(int x,int z,int floor) {
    if (floor!=10) return false;
    if (x>=12 && x<171 && z>=80 && z<248 && (x<100 || z>=128)) {
        if (z>=130 && z<150) return true;
        if (x>=164) return x<169;
        const int i=(x-12)%22, j=(z-80)%24;
        const int bx=x-i+11, bz=z-j+12;
        if ((bx==45 && bz==116) || (bx==133 && bz==164) || (bx==155 && bz==212))
            if (i>=3 && i<19 && j>=3 && j<21) return false;
        // Same staggered side streets as high_street.py. Paved mews
        // remain walkable and the bus circuits keep both outer lanes.
        const int block=((x-12)/22+2*((z-80)/24))%4;
        return i<2 || i>=20 || j<2 || j>=22 ||
               ((x<34 || block==0 || block==2) && i>=10 && i<=12) ||
               ((block==0 || block==1) && j>=10 && j<=13);
    }
    if (x>=12 && x<72 && z>=248 && z<458) {
        if (z>=432) return std::abs(std::hypot(x-38.,z-431.5)-15)<4.2;
        return std::abs(x-23)<=4 || (z>=260 && std::abs(x-53)<=3) ||
               (z<260 && std::abs(x-45)<=2) || (x>=23 && x<=55 && std::abs(z-260)<=2);
    }
    return (x>=21 && x<26 && z>=67 && z<80) || (x>=-18 && x<12 && z>=162 && z<166);
}

constexpr uint32_t kRoadColour=0xffaabcc5;
uint32_t surface(int x, int z, int floor, bool water, bool town) {
    constexpr uint32_t river=0xff235574, walk=0xff657884, roof=0xff2c3b49;
    if (water) return river;
    if (!town) return walk;
    if (street_cell(x,z,floor)) return kRoadColour;
    if (x>=12 && x<171 && z>=80 && z<248 && (x<100 || z>=128)) {
        if (z>=130 && z<150) return river;
        if (floor<=3) return roof;
        if (floor!=10) return 0xff436653;
        if (x>=164) return walk;
        const int block=(z-80)/24*10+(x-12)/22;
        if (block==11 || block==35 || block==56) {
            const int i=(x-12)%22, j=(z-80)%24;
            if (i>=3 && i<19 && j>=3 && j<21) return 0xff928471;
        }
        if (block==41 || block==53 || block==34 || block==46 || block==55 ||
            block==60 || block==62 || block==66) return 0xff47735c;
        return walk;
    }
    if (x>=20 && x<27 && z>=67 && z<80 && floor==10) return walk;
    if (x>=-18 && x<12 && z>=152 && z<182) {
        if (floor<=3) return roof;
        if (z>=167 && z<181 && x>=-11 && x<6) return 0xffa88c6a;
        return walk;
    }
    if (x>=1 && x<71 && z>=23 && z<67) return walk;
    if (floor>15) return river;
    if (floor<-18) return 0xff6b7375;
    const int shade=std::max(0,std::min(7,(10-floor)/4));
    return 0xff29483f + shade*0x050404;
}

HomePlan make_plan(const std::vector<Room>& rooms) {
    HomePlan p;
    for (const auto& r:rooms)
        if (!r.twin && r.z>=128*kSector && r.nx==24 && r.nz==26) p.town=true;
    for (const auto& r:rooms) {
        if (r.twin) continue;
        for (int j=0;j<r.nz;++j) {
            const int z=r.z/kSector+j;
            for (int i=0;i<r.nx;++i) {
                const int k=j+i*r.nz, x=r.x/kSector+i;
                if (r.floor[k]==kWall || r.door[k]>=0 || r.pit[k]!=kNoRoom) continue;
                // The tower's raised foundation distinguishes the populated downs.
                if (p.town && x==150 && z==322 && r.floor[k]==-23) p.sites=true;
                const auto col=p.town && !r.water && r.lane(k) ? kRoadColour :
                               surface(x,z,r.floor[k],r.water,p.town);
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
    // The Wend and the sea are open voids between the physical rooms.
    // Paint these first so the actual bridge decks and piers stay on top.
    if (p.town) {
        auto water=[&](int a,int b,int c,int d,uint32_t colour) {
            int x0=clampi(int(std::round(left+a*s)),0,v.w), x1=clampi(int(std::round(left+c*s)),0,v.w);
            int y0=clampi(int(std::round(top-d*s)),0,v.h), y1=clampi(int(std::round(top-b*s)),0,v.h);
            for (int y=y0;y<y1;++y) std::fill(pix+y*v.w+x0,pix+y*v.w+x1,colour);
        };
        water(-48,130,171,150,0xff235574);
        water(148,96,171,130,0xff235574);
        water(171,96,188,248,0xff204963);
        water(166,248,188,260,0xff204963);
    }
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
    if (v.overview || !p.town || s<5.) return;
    // A subtle centre line distinguishes the five crossings and the A37
    // from ordinary streets. Draw only on road pixels, never across a roof.
    auto lane=[&](double x,int from,int to) {
        const int u=int(std::round(left+x*s)), width=std::max(1,int(s*.055));
        if (u<0 || u+width>v.w) return;
        const int a=std::max(from,int((top-v.h)/s)-2);
        const int b=std::min(to,int(top/s)+2);
        for (int z=a+(a-from)%2;z<b;z+=2) {
            const int start=std::max(0,int(std::round(top-(z+1)*s)));
            const int end=std::min(v.h,int(std::round(top-z*s)));
            for (int y=start;y<end;++y) for (int i=0;i<width;++i) {
                auto& px=pix[y*v.w+u+i];
                if (px==kRoadColour) px=0xfff6f0d9u;
            }
        }
    };
    lane(23.5,67,432);
    lane(53.5,260,432);
    lane(56,128,152);
    lane(89.5,128,152);
    lane(133.5,128,152);
    lane(166.5,128,248);
}
} // namespace

void refresh_plan(Level& level) {
    if (level.number==0) level.plan=make_plan(level.rooms);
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
