// Inside trmap. Only static traversable floor sectors participate. Bridges
// are ordinary streets; empty water, roofs and sealed portals are not edges.
bool destination_at(const View& view,int u,int v,Destination& point) {
    if (u<0 || v<0 || u>=view.w || v>=view.h || view.ppu<=0) return false;
    const double x=view.cx+(u-view.w*.5)/view.ppu, z=view.cz+(view.h*.5-v)/view.ppu;
    if (std::abs(x)>1e8 || std::abs(z)>1e8) return false;
    point={int(std::round(x)),int(std::round(z))};
    return true;
}

int Navigation::bucket(int x,int z) const {
    x-=west;
    z-=south;
    return x>=0 && z>=0 && x<width && z<height ? z*width+x : -1;
}

void Navigation::build(const Level& level) {
    clear();
    nodes.clear();
    heads.clear();
    width=height=0;
    const auto& p=level.plan;
    if (level.number!=0 || !p.town || p.east<=p.west || p.north<=p.south ||
        p.east-p.west>1024 || p.north-p.south>1024) return;
    west=p.west;
    south=p.south;
    width=p.east-west;
    height=p.north-south;
    heads.assign(size_t(width)*height,-1);
    nodes.reserve(heads.size());
    for (int r=0;r<int(level.rooms.size());++r) {
        const Room& room=level.rooms[r];
        if (room.twin || room.water) continue;
        for (int k=0;k<room.sectors();++k) {
            const int floor=room.floor[k];
            if (floor==kWall || room.door[k]>=0 || room.pit[k]!=kNoRoom ||
                (room.sky[k]==kNoRoom && floor-room.ceil[k]<3)) continue;
            const int x=room.x/kSector+k/room.nz,z=room.z/kSector+k%room.nz;
            const int slot=bucket(x,z);
            if (slot<0) continue;
            nodes.push_back({x,z,floor_y(room,k,512,512),r,heads[slot],room.lane(k)});
            heads[slot]=int(nodes.size())-1;
        }
    }
    constexpr int dx[]={1,-1,0,0},dz[]={0,0,1,-1};
    auto connects=[&](const Cell& a,const Cell& b) {
        if (a.room==b.room) return true;
        const Room& r=level.rooms[a.room];
        const int i=b.x-r.x/kSector, j=b.z-r.z/kSector;
        if (i<0 || j<0 || i>=r.nx || j>=r.nz) return false;
        const int k=j+i*r.nz;
        return r.door[k]==b.room || r.pit[k]==b.room || r.sky[k]==b.room;
    };
    for (int i=0;i<int(nodes.size());++i) {
        auto& a=nodes[i];
        for (int dir:{0,2}) {
            const int slot=bucket(a.x+dx[dir],a.z+dz[dir]);
            if (slot<0) continue;
            for (int j=heads[slot];j>=0;j=nodes[j].below) {
                auto& b=nodes[j];
                if (b.edge[dir+1]>=0 || std::abs(a.y-b.y)>2*kClick ||
                    (!connects(a,b) && !connects(b,a))) continue;
                a.edge[dir]=j;
                b.edge[dir+1]=i;
                break;
            }
        }
    }
    for (auto& a:nodes) {
        a.cost=a.road ? 10 : 65;
        if (a.road) for (int j:a.edge)
            if (j<0 || !nodes[j].road) a.cost+=4; // favour the middle of the carriageway
    }
    std::vector<int> todo;
    for (int i=0,piece=0;i<int(nodes.size());++i) {
        if (nodes[i].piece>=0) continue;
        nodes[i].piece=piece;
        todo.assign(1,i);
        while (!todo.empty()) {
            const int k=todo.back();
            todo.pop_back();
            for (int j:nodes[k].edge) if (j>=0 && nodes[j].piece<0) { nodes[j].piece=piece; todo.push_back(j); }
        }
        ++piece;
    }
}

int Navigation::from(int x,int y,int z) const {
    const int n=nearest(x,z,y,1,true);
    return n<0 ? -1 : nodes[n].piece;
}

int Navigation::nearest(int x,int z,int y,int radius,bool start,int piece) const {
    int best=-1;
    double score=1e20;
    const int cx=x>>10, cz=z>>10;
    for (int j=cz-radius;j<=cz+radius;++j) for (int i=cx-radius;i<=cx+radius;++i) {
        const int slot=bucket(i,j);
        if (slot<0) continue;
        for (int n=heads[slot];n>=0;n=nodes[n].below) {
            const auto& a=nodes[n];
            if (a.edge[0]<0 && a.edge[1]<0 && a.edge[2]<0 && a.edge[3]<0) continue;
            if (piece>=0 && a.piece!=piece) continue;
            const double dy=std::abs(double(y)-a.y)/kSector;
            if (start && dy>2.5) continue;
            const double d=std::hypot(i+.5-x/double(kSector),j+.5-z/double(kSector));
            if (d>radius+.75) continue;
            const double value=d+(start ? dy*.8 : std::min(.35,dy*.05));
            if (value<score) { best=n; score=value; }
        }
    }
    return best;
}

bool Navigation::set(Destination point,int y,int piece) {
    clear();
    target=nearest(point.x,point.z,y,6,false,piece);
    if (target<0 && piece>=0) target=nearest(point.x,point.z,y,6,false);
    if (target<0) return false;
    using Entry=std::pair<int,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> todo;
    for (auto& a:nodes) { a.distance=0x3fffffff; a.next=-1; }
    nodes[target].distance=0;
    todo.push({0,target});
    while (!todo.empty()) {
        const auto top=todo.top();
        todo.pop();
        const int i=top.second;
        const auto& a=nodes[i];
        if (top.first!=a.distance) continue;
        for (int j:a.edge) {
            if (j<0) continue;
            auto& b=nodes[j];
            const int d=a.distance+a.cost+b.cost;
            if (d>=b.distance) continue;
            b.distance=d;
            b.next=i;
            todo.push({d,j});
        }
    }
    return true;
}

void Navigation::trace(std::vector<Pace>& out) const {
    out.clear();
    for (int i:path) out.push_back({nodes[i].x+.5,nodes[i].z+.5,nodes[i].road});
    // The search goes by squares. On a road the steps of a slanting line are averaged away; indoors every corner counts.
    const auto raw=out;
    const int n=int(raw.size());
    for (int i=2;i+2<n;++i) {
        int r=0;
        while (r<4 && i-r-1>=0 && i+r+1<n && raw[i-r-1].road && raw[i+r+1].road && raw[i].road) ++r;
        if (!r) continue;
        double x=0,z=0;
        for (int j=i-r;j<=i+r;++j) { x+=raw[j].x; z+=raw[j].z; }
        out[i].x=x/(2*r+1);
        out[i].z=z/(2*r+1);
    }
}

Destination Navigation::point(int index) const {
    const auto& a=nodes[index<0 ? target : path[index]];
    return {a.x*kSector+512,a.z*kSector+512};
}

void Navigation::track(int x,int y,int z) {
    if (!active()) return;
    const int n=nearest(x,z,y,1,true);
    const auto goal=point();
    if (n>=0 && (n==target || nodes[n].next==target) &&
        std::hypot(double(goal.x)-x,double(goal.z)-z)<1.35*kSector &&
        std::abs(double(nodes[target].y)-y)<kSector) { clear(); return; }
    if (origin==n) return;
    origin=n;
    path.clear();
    if (n<0 || nodes[n].next<0) return;
    for (int i=n;i>=0;i=nodes[i].next) path.push_back(i);
}

// Paint in north-up coordinates before the minimap's circular mask and
// camera rotation. Rounded strokes, a dark casing and a white pin centre
// keep guidance legible on both pale streets and dark building footprints.
void Navigation::draw(const View& v,uint32_t* pix,double t) const {
    if (!active()) return;
    auto stroke=[&](double x,double y,double u,double w,double r,uint32_t colour) {
        const double a=std::min(x,u),b=std::max(x,u),c=std::min(y,w),d=std::max(y,w);
        if (a-r>=v.w || c-r>=v.h || b+r<0 || d+r<0) return;
        const int x0=std::max(0,int(a-r)),x1=std::min(v.w,int(b+r+1));
        const int y0=std::max(0,int(c-r)),y1=std::min(v.h,int(d+r+1));
        for (int j=y0;j<y1;++j) for (int i=x0;i<x1;++i) {
            const double dx=std::max(0.,std::max(a-i,i-b)),dy=std::max(0.,std::max(c-j,j-d));
            if (dx*dx+dy*dy<=r*r) pix[j*v.w+i]=colour;
        }
    };
    auto X=[&](int i){return v.w*.5+(point(i).x-v.cx)*v.ppu;};
    auto Y=[&](int i){return v.h*.5+(v.cz-point(i).z)*v.ppu;};
    for (int pass=0;pass<2;++pass) for (int i=1;i<steps();++i) {
        const bool driving=nodes[path[i]].road && nodes[path[i-1]].road;
        const double r=driving?t:t*.63;
        if (!driving && v.ppu*kSector>t*1.9) {
            const double x=(X(i-1)+X(i))*.5, y=(Y(i-1)+Y(i))*.5;
            stroke(x,y,x,y,pass?r:r+1,pass?0xffd4afffu:0xff392364u);
        } else stroke(X(i-1),Y(i-1),X(i),Y(i),pass?r:r+std::max(1.,t*.32),
                      pass?(driving?0xff9c4bffu:0xffd4afffu):0xff321958u);
    }
    const double x=X(-1), y=Y(-1), r=std::max(4.,t*2.45);
    stroke(x,y,x,y,r+1,0xff321958u);
    stroke(x,y,x,y,r,0xffa249ffu);
    stroke(x,y,x,y,r*.44,0xffffffffu);
}
