// The figure was cut in one piece with the knee of the bow. Stations along
// its grain give the tool a blank. Work in the signed field before taking
// the surface off in rings (one zero crossing per radial edge).
void oak_grain(paint::Canvas& c,bool) {
    // A long cut across the rings, worm holes and islands of old ground.
    for (int i=0;i<1400;++i) {
        float x=1024*grain(i), y=1040*grain(i+58);
        vector<float> line;
        for (int j=0;j<14;++j) {
            float t=y-9*j;
            line.push_back(x+4*sin(.046f*x+.021f*t)+1.7f*cos(.009f*t-.073f*x)+.4f*grain(i+j));
            line.push_back(t);
        }
        c.lines(line,i%4?0x362c140c:0x40ffdfac,.4f+grain(i+62)*1.42f);
    }
    for (int i=0;i<3600;++i) {
        float x=grain(i+25)*1024,y=grain(i+45)*1024;
        c.disc(x,y,.4f+grain(i+1),1+grain(i+43)*2,i%6?0x431f1312:0x71ffdb92);
    }
    for (int i=0;i<130;++i) {
        float x=grain(i+507)*1024,y=grain(i+202)*1024;
        if (abs(x-512)<180 && y>139 && y<520) continue;
        for (int k=0;k<18;++k) {
            x+=grain(i*20+k)*5-2.5f;
            y+=grain(i*20+k+53)*5-1.8f;
            c.disc(x,y,grain(i+k)*2.7f,3.4f,0x8fdfab68);
        }
    }
}
struct Rib { float y, wide, deep, z; };
Rib rib(float y) {
    static const Rib ribs[]={
        {7,107,81,-31},{58,108,88,-31},{130,135,111,-19},{194,176,117,-9},
        {226,188,101,-11},{251,166,84,-15},{275,101,69,-20},{294,64,58,-19},
        {312,54,58,-15},{323,53,63,-9},{329,53,81,9},{335,54,86,14},
        {350,58,88,14},{371,64,87,11},{400,73,91,9},{424,75,93,6},
        {455,79,94,6},{477,79,91,5},{501,73,82,1},{523,56,64,-2},
        {537,30,35,-4},{542,.2f,.2f,-4}};
    int k=0;
    while (k<20 && y>ribs[k+1].y) ++k;
    const Rib a=ribs[k], b=ribs[k+1];
    const float t=sat((y-a.y)/(b.y-a.y));
    return {y,a.wide+t*(b.wide-a.wide),a.deep+t*(b.deep-a.deep),a.z+t*(b.z-a.z)};
}
float join(float a,float b,float r) { return std::min(a,b)-.25f*r*sq(sat(1-abs(a-b)/r)); }
float hairline(float a) {
    return 480-120*ease((abs(a)-.42f)/1.43f)-9*bell(a/.23f)+7*sin(3*a);
}
float neck(float a) { return 206+72*abs(sin(a*.5f))+15*sin(2*a); }
float carve(V3 p,Rib r,float a) {
    const float x=abs(p.x), y=p.y, z=p.z;
    float field=(std::sqrt(sq(x/r.wide)+sq((z-r.z)/r.deep))-1)*std::min(r.deep,r.wide);
    if (y<300) {
        const float fold=cos(14*a+.023f*y+2*sin(a*3+y*.018f));
        const float line=y-neck(a);
        field-=ease(-line/31)*(5*fold+2*sin(25*a-y*.038f));
        field-=7*bell(line/9)+4*bell((line+16)/4);
        field+=6*bell(a/.16f)*bell((y-262)/18);
    }
    if (y>330) {
        const float border=y-hairline(a);
        const float wave=12*a+std::copysign((y-458)*.074f,a)+2*sin(3*a);
        const float temple=ease((abs(a)-.45f)/.5f);
        field-=ease((border+temple*13)/(9+temple*29))*(6+2.3f*cos(wave)+1.1f*sin(2*wave));
        field-=(6-4.9f*temple)*bell((border-8)/(9+temple*11));
    }
    if (z<42 || y<329 || y>477) return field;
    const auto oval=[&](float xx,float yy,float w,float h){return bell((x-xx)/w)*bell((y-yy)/h);};
    field+=10*oval(29,425,24,14)-7*oval(31,442+.11f*x,25,8)-6*oval(42,402,22,15);
    field+=4*oval(48,375,12,19)-3*oval(0,342,17,9);
    field-=5*oval(0,368,27,17)+2*oval(4,378,2,7);
    field-=6*oval(6,369,12,4)+7*oval(0,360,16,4);
    field+=2*oval(20,364,4,4)+2*oval(0,352,14,4);
    // Dorsum, tip and wings, then the undercuts of the nostrils.
    const auto tool=[&](float xx,float yy,float zz,float w,float h,float d){
        return (std::sqrt(sq((x-xx)/w)+sq((y-yy)/h)+sq((z-zz)/d))-1)*std::min(w,d);
    };
    field=join(field,tool(0,413,96-(y-413)*.225f,9,36,22),5);
    field=join(field,tool(0,397,109,11,11,20),5);
    field=join(field,tool(10,393,104,8,8,13),4);
    return -join(-field,tool(8,387,116,4,3,5),2);
}
V3 carved(float a,float y) {
    const Rib r=rib(y);
    float lo=.36f, hi=1.7f;
    auto at=[&](float t){return V3{r.wide*sin(a)*t,y,r.z+r.deep*cos(a)*t};};
    for (int k=0;k<14;++k) {
        float t=.5f*(hi+lo);
        if (carve(at(t),r,a)>0) hi=t; else lo=t;
    }
    return at((lo+hi)*.5f);
}
V3 cheek(float x,float y) {
    float a=std::asin(std::clamp(x/rib(y).wide,-.94f,.94f));
    for (int k=0;k<4;++k) a+=(x-carved(a,y).x)/rib(y).wide;
    return carved(a,y);
}
const Paint oak{0xd99d65,.59f,0,kit::PRINT}, braid{0x895232,.54f,0,kit::PRINT};
void gaze(Mesh& m,int l,bool open) {
    if (l==2) return;
    const int n=l?6:15;
    for (float s:{-1.f,1.f}) {
        auto lid=[&](float u,float f){
            float x=13+u*33,y=422+u*4+(f*11-4)*sin(u*pi);
            V3 q=cheek(s*x,y);
            q.z+=.6f+3.6f*sin(u*pi);
            return q;
        };
        if (open) {
            patch(m,n,l?3:8,[&](float u,float v){
                V3 p=lid(u,v);
                p.z+=1.2f+sin(u*pi)*sin(v*pi)*2;
                return p;
            },[](float u,float v,V3){
                const float r=sq((u-.48f)*3.25f)+sq((v-.54f)*1.11f);
                return Paint{r<.11f?0x1b1712u:r<.32f?0x476566u:0xffe4aeu,.28f,.1f,kit::PLAIN};
            },false);
        } else {
            skin(m,n,l?2:5,[&](float u,float v){
                V3 q=lid(u,1.26f*v);
                q.z+=sin(v*pi)*sin(u*pi)-6*sq(v);
                return q;
            },shade(oak,.79f),false);
            vector<V3> seam,brow;
            for (int j=0;j<=n;++j) {
                float t=float(j)/n;
                seam.push_back(lid(t,0)+V3{0,0,.6f});
                brow.push_back(cheek(s*(11+40*t),440+7*sin(3*t)-2*t));
            }
            strip(m,soot,seam,.85f,l?3:5);
            strip(m,{0x613820,.65f},brow,1.62f,l?3:5);
        }
    }
}
void plait(Mesh& m,int l) {
    // Follow the locks from behind her left ear across the shoulder.
    const V3 line[]={{53,463,51},{76,437,24},{81,382,15},{77,330,29},{90,295,53},
        {107,262,70},{108,226,91},{93,189,101},{70,148,97},{66,112,81},{75,78,60}};
    const auto path=[&](float t){
        float f=sat(t)*9.999f;
        int i=int(f);
        return lerp(line[i],line[i+1],f-i);
    };
    const int count=detail(l,49,20,10);
    for (int j=0;j<(l==2?1:3);++j) {
        vector<V3> lock;
        for (int i=0;i<=count;++i) {
            const float t=float(i)/count, a=t*27+j*tau/3, w=(1-.65f*ease((t-.7f)*3));
            lock.push_back(path(t)+(l==2?V3{}:V3{14*sin(a)*w,0,8*sin(2*a)*w}));
        }
        strip(m,shade({0x9f5c38,.5f,0,WOOD},1-.12f*j),lock,l==2?21.f:11.7f,detail(l,6,4,4));
    }
    if (l<2) {
        m.put(move(path(.92f))*rx(.46f)*rz(.24f)).with(bronze).lathe({{18,-9},{19,-7},{17,6},{18,9}},l?9:18);
        m.put({});
    }
}
void bow_make(int part,int l,Mesh& m) {
    if (part==1) return gaze(m,l,true);
    if (part==2) {
        m.put(move({0,16,0})*scale(1,1,.81f)).with({0x879ea0,.12f,0,WATER}).lathe({{147,0},{0,0}},detail(l,40,21,9));
        return;
    }
    const int w=detail(l,74,37,16), h=detail(l,55,25,13);
    patch(m,w,h,[](float u,float v){
        float a=(u-.5f)*tau;
        a-=.63f*sin(a);
        const float y=v<.42f?10+317*v/.42f:v<.8f?327+116*(v-.42f)/.38f:443+99*(v-.8f)/.2f;
        return carved(a,y);
    },[](float u,float,V3 p){
        float a=(u-.5f)*tau;
        a-=.63f*sin(a);
        const float salt=sin(p.y*.14f+sin(p.x*.13f))*sin(.17f*p.z)+sin(p.x*.29f+.04f*p.y);
        Paint c=oak;
        if (p.y<hairline(a) && p.y>325) {
            const float x=abs(p.x), y=p.y;
            c.open=1-.47f*bell((y-424)/15)*bell((x-30)/24);
            c.open*=1-.52f*bell((y-388)/6)*bell(x/17)-.39f*bell((y-353)/4)*bell(x/19);
            c.open*=1-.46f*bell((y-406)/18)*bell((x-12)/5);
            c.rgb=mix(0xdb9b6d,0xffdfae,.56f+.1f*salt);
            if (p.z>80) c.rgb=mix(c.rgb,0x9e3926,.78f*bell((y-365)/7)*bell(x/18));
        } else if (p.y>=hairline(a)) {
            const float edge=ease((p.y-hairline(a))/14);
            c=shade(braid,.68f+.28f*cos(12*a+std::copysign((p.y-458)*.074f,a)+2*sin(3*a)));
            c.rgb=mix(0xc29367,c.rgb,edge);
        }
        const float d=p.y-neck(a);
        if (d<0) c.rgb=mix(0x378882,0xce9461,ease((salt-.58f)+bell((p.y-51)/39)));
        if (abs(d)<9 || abs(d+19)<3) c.rgb=mix(0xf4c968,0xb36e33,.35f+.38f*salt);
        c.open*=(.66f+.34f*ease((p.y-26)/82))*(1-.47f*bell((p.y-318)/16));
        return c;
    });
    gaze(m,l,false);
    plait(m,l);
    if (l<2) {
        vector<V3> mouth,split;
        for (int i=0;i<=22;++i) {
            const float x=i*2.f-22;
            mouth.push_back(cheek(x,365-1.4f*cos(x*.31f)-.053f*abs(x))+V3{0,0,.45f});
        }
        strip(m,{0x592e25,.83f,0,WOOD},mouth,1.12f,l?3:6);
        for (int i=0;i<=56;++i) {
            float t=i/56.f, y=469-233*t;
            split.push_back(cheek(-54+40*t+4*sin(t*15)+3*grain(i),y)+V3{-.6f,0,1.05f});
        }
        strip(m,{0x432012,.9f},split,1.03f,l?3:4);
        if (!l) for (int j:{4,25,33,48}) {
            vector<V3> branch;
            for (int i=0;i<6;++i) {
                V3 q=split[j+i];
                branch.push_back(cheek(q.x-i*2.1f,q.y)+V3{-.64f,0,.86f});
            }
            strip(m,soot,branch,.46f,4);
        }
        if (!l) {
            for (float s:{-1.f,1.f}) {
                bead(m,soot,cheek(8*s,388)+V3{0,0,1},{3.2f,1.52f,1.4f},8,4);
                // Gold leaf survives in the routed channels of her collar.
                vector<V3> border;
                for (int i=0;i<=23;++i) {
                    const float a=s*i*.077f;
                    border.push_back(carved(a,neck(a)-4));
                }
                strip(m,gold,border,2.31f,5);
                vector<V3> rim;
                for (int i=0;i<=21;++i) {
                    const float a=s*i*.084f;
                    rim.push_back(carved(a,hairline(a)+6));
                }
                strip(m,shade(braid,.7f),rim,3.8f,5);
            }
        }
    }
    m.put(scale(1,1,.81f)).with(bronze).lathe({{0,0},{156,0},{162,7},{162,19},{155,23},{146,21},{144,10},{0,9}},detail(l,41,20,8));
}
void bow_pose(const Look& l,Pose* p) {
    static Visit v;
    static float open=0;
    const float target=l.hour<1?1.f:0.f;
    if (v.start(l)) open=target;
    open+=(target-open)*(1-std::exp(-4*l.dt));
    const float f=ease(open);
    p[1].shown=f>.001f;
    p[1].at=move({0,420,0})*scale(1,f,1)*move({0,-420,0});
}
