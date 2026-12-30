// Surface nets. Put one vertex at the mean of the crossings of a cell. Each
// crossed grid edge then gives one quad. One extra sample ring outside the clay.
float join(float a, float b, float k) {
    return std::min(a,b) - .25f * k * sq(sat(1 - std::abs(a-b)/k));
}
float egg(V3 p, V3 c, V3 r) {
    p = p - c;
    return (length({p.x/r.x,p.y/r.y,p.z/r.z}) - 1) * std::min({r.x,r.y,r.z});
}
float bone(V3 p, V3 a, V3 b, float r, float tip) {
    const V3 d = b - a;
    const float t = sat(dot(p-a,d) / dot(d,d));
    return length(p-a-d*t) - (r + (tip-r)*t);
}
template<class Field, class Finish>
void carve(Mesh& m, V3 lo, V3 hi, float pitch, Field field, Finish finish) {
    const auto count = [&](float d) { return int(std::ceil(d/pitch))+3; };
    const int nx = count(hi.x-lo.x), ny = count(hi.y-lo.y), nz = count(hi.z-lo.z);
    lo = lo - V3{pitch,pitch,pitch};
    const int step[] = {1,nx,nx*ny};
    std::vector<float> f(size_t(nx)*ny*nz);
    std::vector<uint32_t> index(f.size());
    const auto point = [&](int x, int y, int z) { return lo + V3{float(x),float(y),float(z)} * pitch; };
    for (int z=0, i=0; z<nz; ++z) for (int y=0; y<ny; ++y) for (int x=0; x<nx; ++x) f[i++] = field(point(x,y,z));
    V3 corner[8];
    int offset[8];
    for (int j=0; j<8; ++j) {
        corner[j] = V3{float(j&1),float((j>>1)&1),float(j>>2)} * pitch;
        offset[j] = (j&1) + ((j>>1)&1)*nx + (j>>2)*nx*ny;
    }
    for (int z=0; z<nz-1; ++z) for (int y=0; y<ny-1; ++y) for (int x=0; x<nx-1; ++x) {
        const int i = x + nx*(y+ny*z);
        int mask = 0;
        for (int j=0; j<8; ++j) if (f[i+offset[j]]<0) mask |= 1<<j;
        if (!mask || mask==255) continue;
        V3 mean;
        int hits = 0;
        for (int j=0; j<7; ++j) for (int a=0; a<3; ++a) if (!(j & (1<<a))) {
            const int b = j | (1<<a);
            const float u = f[i+offset[j]], v = f[i+offset[b]];
            if ((u<0)==(v<0)) continue;
            mean = mean + lerp(corner[j],corner[b],u/(u-v));
            ++hits;
        }
        V3 p = point(x,y,z) + mean*(1.f/float(hits));
        const auto slope = [&](V3 d) { return field(p+d) - field(p-d); };
        const float h = pitch*.43f;
        V3 n = unit({slope({h,0,0}),slope({0,h,0}),slope({0,0,h})});
        p = p - n * std::clamp(.6f*field(p),-.28f*pitch,.28f*pitch);
        const float open = .36f + .64f*sat(field(p+n*(pitch*1.7f))/(pitch*1.65f));
        const Paint paint = finish(p,n,open);
        index[i] = m.with(paint).vertex(p,n);
        if (!x || !y || !z) continue;
        for (int a=0; a<3; ++a) if ((f[i]<0)!=(f[i+step[a]]<0)) {
            int u=step[(a+1)%3], v=step[(a+2)%3];
            if (f[i]>=0) std::swap(u,v);
            m.face(index[i],index[i-u],index[i-u-v],index[i-v]);
        }
    }
}

// Left hand in the carver's space, back uppermost. The index lies along z.
// The arch of the metacarpals falls away towards the two folded fingers.
struct Finger { V3 root, first, second, pad; float r; };
constexpr Finger fingers[] = {
    {{-12,1,2},{-12,2.8f,20},{-12,3.1f,30},{-12,3.3f,37.5f},4.4f},
    {{-3,2,3},{-3,-7,18},{-4,-17,12},{-5,-16,4},4.65f},
    {{6,1,1},{6.7f,-9,13},{5.8f,-17.6f,7},{4,-15,0},4.26f},
    {{13.8f,-1,-3},{15.1f,-10,6},{14,-16,1},{12,-14,-5},3.65f},
    {{-11,-4,-23},{-20,-8,-12},{-23,-8,1},{-21,-6,10},4.98f}
};
float palm(V3 p) {
    float d = egg(p,{0,-1,-12},{17.8f,7.25f,21});
    d = join(d,egg(p,{0,0,-34},{13.7f,8.7f,22}),5);
    d = join(d,egg(p,{-9,-6,-15},{8,5.5f,13}),3);
    d = join(d,egg(p,{10,-5,-15},{6,4,14}),2.5f);
    for (int j=0; j<5; ++j) {
        const auto& b=fingers[j];
        if (std::abs(p.x-b.root.x) > (j==4 ? 21 : 13)) continue;
        const float r=b.r;
        float f=bone(p,b.root,b.first,r*1.16f,r*1.025f);
        f=join(f,bone(p,b.first,b.second,r*.93f,r*.81f),1.15f);
        f=join(f,bone(p,b.second,b.pad,r*.80f,r*.84f),.85f);
        if (j<4) {
            f=join(f,bone(p,b.root,V3{b.root.x*.65f,1,-19},r*1.21f,4),2.7f);
            f=join(f,bone(p,b.root+V3{0,4.5f,-2},{b.root.x*.45f,5.5f,-29},1.42f,1.08f),1.25f);
        }
        d=join(d,f,.45f+2.15f*ease((3-p.z)/6)*ease((p.y+12)/5));
    }
    // Chisel fracture through the wrist.
    return std::max(d,-41-p.z+.22f*p.x-.32f*p.y+1.38f*std::sin(.61f*p.x+.35f*p.y)+.7f*std::sin(1.6f*p.y));
}
// Press a shallow nail plate and the dark line at its root onto the pad.
// Cast rays onto the same field as the knuckle so each edge beds into stone.
void marks(Mesh& m) {
    for (int k=0;k<5;++k) {
        const auto& f=fingers[k];
        const V3 along=unit(f.pad-f.second), out=k==4 ? V3{-1,0,0} : k ? V3{0,-1,0}:V3{0,1,0};
        const V3 side=unit(cross(along,out)),up=unit(cross(side,along));
        const auto surface=[&](V3 centre,V3 normal,float lift) {
            V3 p=centre+normal*(f.r*1.35f);
            for (int i=0;i<7;++i) p=p-normal*std::clamp(palm(p),-.45f,1.2f);
            return p+normal*lift;
        };
        const uint32_t base=uint32_t(m.v.size());
        std::vector<V3> root;
        for (int j=0;j<=6;++j) for (int i=0;i<=8;++i) {
            const float u=float(i)/4-1,v=float(j)/6;
            const V3 normal=unit(up+side*(u*.55f)+along*(v*v*.42f));
            const float z=-4.7f+6.6f*v+.88f*u*u*(1-2*v);
            const V3 a=f.pad+along*z+side*(u*.565f*f.r);
            const V3 p=surface(a,up,.1f+.26f*(1-u*u));
            m.with({j==6 ? 0x80766aU:0x494649U,.22f,.12f,STONE,.86f}).vertex(p,normal);
            if (!j) root.push_back(p);
            if (i && j) {
                const uint32_t b=base+9*j+i;
                m.face(b-10,b-9,b,b-1);
            }
        }
        m.with({0x24222b,.55f,0,STONE,.66f}).tube(root,.146f,5);
        if (k==4) continue;
        for (float shift : {-.65f,.39f}) {
            std::vector<V3> fold;
            for (int j=-4;j<=4;++j) {
                const float u=float(j)/4;
                const V3 n=unit(up+side*u);
                const V3 c=f.first+along*(shift+.72f*sq(u));
                fold.push_back(surface(c,n,-.03f));
            }
            m.tube(fold,.125f,4);
        }
    }
}
// Incised life line and transverse folds. Stop short of the little finger.
void palm_lines(Mesh& m) {
    for (int j=0;j<3;++j) {
        std::vector<V3> trace;
        for (int k=0;k<=18;++k) {
            const float t=float(k)/18;
            V3 p=j==0 ? V3{-10+7*std::sin(3*t),-14,-3-23*t} :
                j==1 ? V3{-8+21*t,-14,-6-5*t+2*std::sin(t*3)}:V3{-4+16*t,-14,-1-4*t};
            for (int i=0;i<8;++i) p.y+=std::clamp(palm(p),-1.f,2.f);
            trace.push_back(p);
        }
        m.with({0x27202a,.61f,0,STONE,.7f}).tube(trace,.17f,5);
    }
}
// Sample at half pitch first. Collapse short edges on broad, nearly
// flat patches in disjoint pairs, retaining the tight radii of the pads.
// Then put each surviving vertex back on the zero set before shading it.
template<class Finish>
void polish(Mesh& m,Mesh& fine,Finish finish) {
    struct Edge { uint32_t a,b; float cost; };
    struct Point { V3 p,n; uint32_t id; bool busy; };
    std::vector<Point> v;
    std::vector<Edge> edges;
    for (const auto& q : fine.v) v.push_back({{q.p[0],q.p[1],q.p[2]},
        unit({float(q.n[0]),float(q.n[1]),float(q.n[2])}),uint32_t(v.size()),false});
    auto& tris=fine.i;
    const auto grad=[](V3 p) {
        const auto diff=[&](V3 d) { return (palm(p+d)-palm(p-d))/.64f; };
        return V3{diff({.32f,0,0}),diff({0,.32f,0}),diff({0,0,.32f})};
    };
    for (int pass=0;pass<9 && tris.size()>33000;++pass) {
        edges.clear();
        for (size_t i=0;i<tris.size();++i) {
            const uint32_t a=tris[i],b=tris[i%3==2 ? i-2 : i+1];
            if (a>=b) continue;
            const V3 d=v[a].p-v[b].p;
            const float turn=1-dot(v[a].n,v[b].n);
            edges.push_back({a,b,dot(d,d)*(1+12*turn)});
        }
        std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b) { return a.cost<b.cost; });
        int left=int(tris.size()-33000)/6;
        for (auto& q : v) q.busy=false;
        for (const auto& e : edges) {
            Point& a=v[e.a]; Point& b=v[e.b];
            if (a.busy || b.busy) continue;
            a.busy=b.busy=true;
            a.p=(a.p+b.p)*.5f; a.n=unit(a.n+b.n);
            b.id=e.a;
            if (--left<=0) break;
        }
        size_t to=0;
        for (size_t i=0;i<tris.size();i+=3) {
            const uint32_t a=v[tris[i]].id,b=v[tris[i+1]].id,c=v[tris[i+2]].id;
            if (a==b || a==c || b==c) continue;
            tris[to++]=a; tris[to++]=b; tris[to++]=c;
        }
        tris.resize(to);
    }
    for (size_t i=0;i<v.size();++i) if (v[i].id==i) {
        V3 p=v[i].p;
        for (int j=0;j<2;++j) {
            const V3 g=grad(p);
            p=p-g*std::clamp(palm(p)/std::max(.2f,dot(g,g)),-.41f,.41f);
        }
        V3 n=unit(grad(p));
        const float open=.39f+.61f*sat(palm(p+n*2.6f)/2.45f);
        v[i].id=m.with(finish(p,n,open)).vertex(p,n);
    }
    for (uint32_t i : tris) m.i.push_back(v[i].id);
}
void hand_make(int part, int lod, Mesh& m) {
    const int n=detail(lod,44,24,10);
    if (!part) {
        m.with(ebony).lathe({{0,3},{44,3},{46,5},{46,9},{43,11},{42,15},{0,15}},n);
        m.with(brass).lathe({{46.2f,7},{46.2f,8}},n);
        m.with(antique).lathe({{0,15},{13,15},{10,18},{4,20},{3,24},{3,49},{5,51},{6,55},{4,61}},n/2);
        return;
    }
    m.put(move({0,67,25}) * rx(-.28f) * rz(-1.31f));
    const auto finish=[](V3& p,V3& nrm,float open) {
        float rub=0;
        for (const auto& b : fingers) rub=std::max(rub,ease((10-length(p-b.pad))*.16f));
        const float broken=ease((-p.z-33)*.15f)*sat(-nrm.z*1.6f);
        const float patina=.48f+.13f*std::sin(p.x*.23f+p.z*.12f+.8f*std::cos(.33f*p.y))+.08f*grain(p.x+7*p.y+23*p.z);
        const uint32_t colour=stain(stain(0x30323b,0x626773,patina*.64f),0x928578,broken*.7f);
        return Paint{stain(colour,0x63656a,rub),.5f-.32f*rub+.31f*broken,.12f,STONE,open*(.72f+.28f*sat((p.y+12)/16))};
    };
    const V3 lo{-30,-25,-52},hi{22,12,45};
    if (!lod) {
        Mesh fine;
        carve(fine,lo,hi,.765f,palm,[](V3,V3,float) { return Paint{}; });
        polish(m,fine,finish);
        marks(m); palm_lines(m);
    } else carve(m,lo,hi,lod==1 ? 2.87f:6.7f,palm,finish);
}
void hand_pose(const Look& l, Pose* p) {
    static Absence memory;
    static float a;
    if (memory.begin(l)) a=.66f;
    if (!l.seen && l.unseen>0 && l.away>1) a=bearing(l.her);
    p[1].at=ry(a);
}

// The sitters share the potter's thumbprint, but their elbows, chins and
// raised knees tell who is asleep, who is listening and who is counting.
struct Sitter { float lean, tilt, turn, tall, knee, other; int gesture; uint32_t slip; };
constexpr Sitter people[] = {
    {-3,-.18f,.53f,1.01f,23,18,0,0x277f78}, {3,.08f,-.32f,.91f,16,23,1,0xf3d69a},
    {0,.19f,.14f,1.08f,21,21,2,0x924331}, {5,-.17f,-.55f,.96f,24,14,3,0x447e87},
    {-2,.02f,-.06f,1.02f,18,24,4,0xe5b764}, {2,.22f,.48f,.88f,16,16,1,0x247e77},
    {1,-.09f,-.41f,1.06f,25,19,2,0xde833a}, {0,-.23f,.77f,.98f,19,24,3,0x376789}
};
void sitter(Mesh& m, int j, int lod) {
    const auto& s=people[j];
    const V3 head{s.lean,48,1};
    const Mat face=move(head)*ry(s.turn)*rz(s.tilt), inv=rz(-s.tilt)*ry(-s.turn);
    const auto field=[&](V3 p) {
        V3 q=inv.turn(p-head);
        float d=egg(p,{0,8,0},{14,9,12});
        d=join(d,bone(p,{0,11,0},{s.lean,31,-1},10.7f,9.8f),4);
        d=join(d,bone(p,{s.lean,34,-1},head,5,4.5f),2);
        float skull=egg(q,{0,1,0},{9,11,8.6f});
        skull=join(skull,egg(q,{0,-3,2},{7.2f,7.3f,7}),1.8f);
        skull=join(skull,bone(q,{0,1,8},{0,-3,10},1.55f,1.8f),.8f);
        skull=join(skull,egg(q,{0,6,-2},{9.6f,7,8.8f}),.6f);
        if (j%3==0) skull=join(skull,egg(q,{0,12,-3},{5.7f,5,5}),1);
        d=join(d,skull,1.6f);
        for (float a : {-1.f,1.f}) {
            const V3 knee{a*(j%2 ? 8 : 7),a<0 ? s.knee:s.other,14}, hip{a*7,8,1};
            d=join(d,bone(p,hip,knee,6.3f,5.1f),2);
            d=join(d,bone(p,knee,{a*7,4,19},4.6f,3.4f),1.3f);
            d=join(d,egg(p,{a*7,2.6f,22},{4,3.5f,6}),1.3f);
            const V3 shoulder{s.lean+a*9,31,-1};
            V3 elbow{a*14,19,7}, hand=knee+V3{0,4,1};
            switch(s.gesture) {
            case 0: elbow.z=0; hand={a*17,4,-7}; break;
            case 1: elbow.z=10; hand={-a*2,25+a*3,14.6f}; break;
            case 2: elbow={a*12,25,11}; hand=face({a*6,-6,6}); break;
            case 3: if (a<0) { elbow=knee+V3{-4,3,0}; hand=face({-8,-3,3}); } break;
            default: break;
            }
            d=join(d,bone(p,shoulder,elbow,4.8f,3.6f),2.4f);
            d=join(d,bone(p,elbow,hand,3.5f,3.1f),.55f);
            if (s.gesture==1) {
                const V3 notch=lerp(elbow,hand,.42f);
                d=std::max(d,-bone(p,notch+V3{-3*a,2,-2},hand+V3{0,2,-3},1.5f,1.1f));
            }
        }
        return std::max(d,-p.y);
    };
    const float x=-163+float(j)*46.5f;
    m.put(move({x,10,4*std::sin(float(j)*2)}) * ry(-s.turn*.28f) * scale(.93f,s.tall,.96f));
    const auto body=m.at;
    if (lod<2) {
        m.with({0x28150f,.91f,0,CLOTH,.26f});
        oval(m,{0,.06f,4},{15,.24f,16},lod ? 7:13,2);
    }
    carve(m,{-23,-3,-15},{23,69,30},detail(lod,354,720,1450)*.01f,field,[&](V3& p,V3&,float open) {
        const V3 q=inv.turn(p-head);
        if (s.gesture==1 && p.z>7 && p.y>16 && p.y<32) {
            const float cut=1-sat(std::abs(p.z-10)/4);
            open*=1-.75f*cut;
        }
        const float fleck=grain(p.x+13*p.z+p.y*.27f);
        const float dye=q.y>4-.42f*std::abs(q.x) && p.y>44 ? .82f : p.y>24 && p.y<35 ? .86f : .04f;
        const uint32_t soil=stain(0xad482d,0xf49e61,.57f+.25f*std::sin(p.y*.55f+float(j))+.31f*fleck);
        return Paint{stain(soil,s.slip,dye*(.48f+.52f*fleck)),.77f,0,STONE,open*(.62f+.38f*sat(p.y/7))};
    });
    if (lod==2) return;
    m.put(body*face);
    for (float a : {-1.f,1.f}) {
        m.with({0x47251c,.76f,0,STONE,.55f}).tube({{a*1.4f,-.5f,8.85f},{a*3.4f,-.6f,8.26f},{a*5.6f,.15f,7}},.49f,4);
    }
    if (!lod) m.with({0x6e2e1b,.75f}).tube({{-2,-5.4f,8.4f},{0,-5.6f,8.8f},{2,-5.2f,8.4f}},.44f,4);
    if (!lod) {
        // One loop of pale slip pressed into the headcloth and a nick at each
        // temple. Several still have the little ear plugs.
        m.with({0xf2c588,.78f,0,STONE}).tube({{-7,4,5},{-4,4.9f,7.3f},{0,5.3f,8},{4,4.9f,7.3f},{7,4,5}},.57f,4);
        for (float a : {-1.f,1.f}) {
            m.with({j%2 ? 0x5c271aU : 0xac482aU,.77f,0,STONE});
            oval(m,{a*8.1f,-1.6f,1},{1.65f,2.36f,1.9f},5,3);
        }
        m.put(body).with({0x713522,.78f,0,STONE,.53f});
        for (float a : {-1.f,1.f}) {
            m.tube({{a*4,4.3f,24},{a*7,5.6f,24.8f},{a*10,4.3f,24}},.47f,4);
        }
    }
    if (j==7) {
        m.put(body*face);
        for (int k=0;k<3;++k) {
            std::vector<V3> plait;
            for (int i=0;i<=12;++i) {
                const float t=float(i)/12, a=t*14+float(k)*tau/3;
                plait.push_back({-6-4*std::sin(t*pi)+1.38f*std::sin(a),6-27*t,5+6*t+1.1f*std::cos(2*a)});
            }
            m.with({k==1 ? 0x69301cU : 0x934421U,.7f,0,STONE}).tube(plait,1.33f,4);
        }
    }
}
void clay_make(int part,int lod,Mesh& m) {
    if (!part) {
        m.put(rx(-pi*.5f)).with(ebony).plate(-192,-37,192,37,3,10,6,1.6f,lod ? 1:4);
        for (int j=0;j<7;++j) sitter(m,j,lod);
    } else sitter(m,7,lod);
}
void clay_pose(const Look& l,Pose* p) {
    static Absence memory;
    memory.begin(l);
    if (memory.looked) memory.passed(l,.83f+grain(float(memory.turns)+.31f*float(l.visits))*2.5f);
    p[1].shown=(memory.turns%2)!=0;
}
