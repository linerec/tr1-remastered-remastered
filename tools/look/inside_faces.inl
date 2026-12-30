// Clip in the plane of A, including the two depth limits. Shared edges have zero area.
float overlap(const Face& a,const Face& b,float gap) {
    if(dot(a.n,b.n)<.999390827f || min(a.area,b.area)<.00999f)return 0;
    P u[12],v[12];
    copy(b.p,b.p+3,u);
    int n=3;
    for(int j=0;j<5 && n;++j) {
        P o=a.p[j%3],d=j<3?cross(a.n,a.p[(j+1)%3]-o):a.n*(j==3?1.f:-1.f);
        float offset=j<3?0:gap;
        int m=0;
        P s=u[n-1]; float x=dot(s-o,d)+offset;
        for(int i=0;i<n;++i) {
            P t=u[i]; float y=dot(t-o,d)+offset;
            if((x<0)!=(y<0))v[m++]=s+(t-s)*(x/(x-y));
            if(y>=0)v[m++]=t;
            s=t; x=y;
        }
        n=m; copy(v,v+n,u);
    }
    float area=0;
    for(int i=2;i<n;++i) area+=dot(a.n,cross(u[i-1]-u[0],u[i]-u[0]));
    return .5f*area;
}
void pairs(const Tree& t,float distance) {
    // Patrol's 24 bit depth and near plane 32 city units, one depth step.
    float gap=max(.015f,distance*distance*(434.f/32)/16777215.f);
    for(int i=0;i<int(t.f.size());++i) {
        auto& a=t.f[i];
        if(a.glass || a.area<.01f)continue;
        Box box=a.bounds();
        for(int k=0;k<int(t.nodes.size());) {
            auto& n=t.nodes[k];
            if(!box.near_box(n.b,gap)){ k=n.next; continue; }
            ++k;
            for(int r=n.first;r<n.end;++r) {
                int j=t.order[r]; if(j<=i)continue;
                auto& b=t.f[j];
                if(b.glass || b.area<.01f || !box.near_box(b.bounds(),gap))continue;
                float area=overlap(a,b,gap);
                if(area<=.01f)continue;
                float diff=fabsf(dot(b.mid()-a.p[0],a.n));
                char info[96];
                sprintf(info,"indices %d %d materials %d %d",a.id,b.id,a.mat,b.mat);
                note(diff<.015f?"pair":"depth",a.mid(),diff,area,a.obj,b.obj,info);
            }
        }
    }
}
// BC6H unsigned mode 11 used by room_bake. Texels in the two light layers.
P light(const uint8_t* src,int side,int layer,int x,int y) {
    auto block=src+size_t(layer)*side*side+((y/4)*(side/4)+x/4)*16;
    if((block[0]&31)!=3)throw runtime_error("BC6 mode");
    auto bits=[&](int at,int n){
        int v=block[at/8]; if(at/8<15)v|=block[at/8+1]<<8;
        return (v>>(at%8))&((1<<n)-1);
    };
    auto e=[&](int i) { int v=bits(5+10*i,10); return v==0?0:v==1023?65535:v*64+32; };
    int k=(y%4)*4+x%4;
    const int weight[]={0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};
    int w=weight[k?bits(64+4*k,4):bits(65,3)];
    auto c=[&](int i){return half(uint16_t(((e(i)*(64-w)+e(i+3)*w+32)>>6)*31>>6));};
    return {c(0),c(1),c(2)};
}
struct Seam { P normal,lit; int obj; };
map<array<int,6>,Seam> borders;
void inspect(const Face& t,const rm::Vertex** v,int deep,int layer) {
    int key=t.mat&0x3ff;
    bool pic=key&rm::PICTURE;
    if(pic || key&rm::TILE) {
        if(unsigned(key&255)>=(pic?pack[deep].sheets:pack[deep].tiles))note("missing",t.mid(),float(key),t.area,t.obj);
        P uv[3];
        for(int k=0;k<3;++k)uv[k]={half(v[k]->uv[0]),half(v[k]->uv[1]),0};
        float scale=pic?1024.f:512.f;
        texture(t,(uv[1]-uv[0])*scale,(uv[2]-uv[0])*scale,key+deep*1024);
        for(int k=0;k<3;++k) {
            int j=(k+1)%3;
            float d=len(t.p[j]-t.p[k]);
            if(d>20 && len(uv[j]-uv[k])<=1.0001f){note("singleTile",t.mid(),d,t.area,t.obj);break;}
        }
    }
    if(t.glass || t.area<.001f || v[0]->lm[0]==65535)return;
    size_t n;
    auto l=pack[deep].get<uint8_t>("LGHT",n);
    int s=pack[deep].side;
    require(size_t(layer+1)*2*s*s<=n,"light range");
    for(int k=0;k<3;++k) {
        int j=(k+1)%3;
        if(len(t.p[k]-t.p[j])<.1f)continue;
        array<int,6> edge;
        for(int a=0;a<3;++a) {
            edge[a]=int(lround(t.p[k][a]*1000)); edge[a+3]=int(lround(t.p[j][a]*1000));
        }
        if(lexicographical_compare(edge.begin()+3,edge.end(),edge.begin(),edge.begin()+3))
            swap_ranges(edge.begin(),edge.begin()+3,edge.begin()+3);
        auto pos=[&](int a){return min(s-1,int((v[k]->lm[a]+v[j]->lm[a])*s/131070));};
        P sky=light(l,s,layer*2+1,pos(0),pos(1)),lamp=light(l,s,layer*2,pos(0),pos(1));
        P val=sky+lamp;
        auto q=borders.emplace(edge,Seam{t.n,val,t.obj});
        auto& other=q.first->second;
        if(q.second || dot(other.normal,t.n)<.99939f)continue;
        ++totals["litEdges"];
        float jump=len(other.lit-val)/(.03f+max(len(other.lit),len(val)));
        if(jump>.35f)note("lightSeam",(t.p[k]+t.p[j])*.5f,jump,t.area,t.obj,other.obj);
    }
}
// Probe across a boundary in its own plane. Missing at 3 mm but present
// further out is a possible split at a butt joint, including a partial edge.
void joints(const Tree& t) {
    for(const Face& f:t.f) {
        if(f.glass || f.area<.01f)continue;
        for(int i=0;i<3;++i) {
            P a=f.p[i],edge=f.p[(i+1)%3]-a;
            float d=len(edge);
            if(d<.1f)continue;
            P across=unit(cross(edge,f.n));
            int n=min(32,1+int(d*2));
            for(int k=0;k<n;++k) {
                auto at=a+edge*((k+.5f)/n);
                auto test=[&](float x) {
                    auto h=t.ray(at+across*x+f.n*.004f,f.n*(-1),.008f);
                    return h.id>=0 && dot(t.f[h.id].n,f.n)>.99939f?h.id:-1;
                };
                if(test(.00301f)>=0)continue;
                int j=test(.03f);
                if(j<0)continue;
                float left=.003f,right=.03f;
                for(int step=0;step<7;++step) {
                    float mid=.5f*(left+right);
                    if(test(mid)>=0)right=mid;else left=mid;
                }
                note("joint",at,right,f.area,f.obj,t.f[j].obj); break;
            }
        }
    }
}
void faces(const Tree& t,const rm::Plan& p) {
    joints(t);
    borders.clear();
    pairs(t,hypotf(p.w,p.d));
    for(int i=0;i<int(objects.size());++i) {
        auto& o=objects[i];
        if(!o.copy || o.first==o.end || t.f[o.first].glass)continue;
        P foot=(o.box.l+o.box.h)*.5f; foot.y=o.box.l.y;
        float gap=1e5f;
        for(int j=o.first;j<o.end;++j)for(P q:t.f[j].p)if(q.y<foot.y+.002f) {
            auto h=t.ray(q+P{0,.20f,0},{0,-1,0},5,i);
            if(h.id>=0 && fabsf(h.d-.20f)<fabsf(gap))gap=h.d-.20f;
            if(fabsf(gap)<.005f)break;
        }
        if(fabsf(gap)>.03f)note(gap<0?"sunk":"unsupported",foot,gap,0,i);
        auto d=o.box.h-o.box.l;
        float px=(d.x+d.y+d.z);
        if(px>.3f)for(P dir:{P{1,0,0},P{0,0,1}}) {
            P center=(o.box.h+o.box.l)*.5f;
            auto hit=t.ray(center,dir,dot(d,dir)*.5f,i);
            if(hit.id>=0 && fabsf(t.f[hit.id].n.y)<.1f)note("intersection",center,hit.d,0,i,t.f[hit.id].obj);
        }
    }
    // Lines of sight from walkable eye positions. Record open rays separately from single-sided hits.
    auto nav=get<uint8_t>("NAVG")+p.nav;
    for(unsigned z=1;z<p.nz;z+=10)for(unsigned x=1;x<p.nx;x+=10)if(nav[z*p.nx+x]) {
        P eye{(x+.5f)*.2f-p.w/2,1.6f,(z+.5f)*.2f-.35f-p.d};
        for(int a=0;a<16;++a) {
            P dir{cosf(a*.39269908f),0,sinf(a*.39269908f)};
            auto h=t.ray(eye,dir,120);
            ++totals["eyeRays"];
            if(h.id<0)note("openRay",eye,float(a));
            else if(!t.f[h.id].glass && dot(dir,t.f[h.id].n)>0)note("back",eye+dir*h.d,h.d,t.f[h.id].area,t.f[h.id].obj);
        }
    }
}
void plant_faces() {
    for(int i=0;i<10;++i) {
        Face a{},b{};
        a.p[0]={float(i),0,0}; a.p[1]={float(i)+1,0,0}; a.p[2]={float(i),1,0}; a.finish();
        b=a; for(P& v:b.p)v.z=.001f*(i+1);
        require(overlap(a,b,.015f)>.49f,"missed overlap");
        for(P& v:b.p)v.z+=.02f;
        require(!overlap(a,b,.015f),"false overlap");
        Tree t; t.f={a}; t.build();
        P eye{float(i)+.1f,.1f,-1};
        require(t.ray(eye,{0,0,1},2).id==0 && t.ray(eye,{0,0,1},2,-1,true).id==-1 &&
                t.ray(eye,{0,1,0},2).id==-1,"missed back or opening");
    }
    planting=true;
    for(int k=0;k<10;++k) {
        Face a{}; a.obj=0; a.p[1]={1,0,0};a.p[2]={0,1,0};a.finish();
        texture(a,{1,0,0},{0,3.f+k,0},k);
        texture(a,{1,0,0},{2,0,0},k);
        tex.clear();
        for(float size:{1.f,1.f,1.f,3.f})texture(a,{size,0,0},{0,size,0},k);
        density(); tex.clear();
        Face b=a;
        float d=.005f+k*.002f;
        b.p[0]={1,-d,0}; b.p[1]={0,-d,0}; b.p[2]={0,-1,0}; b.finish();
        Tree t; t.f={a,b}; t.build(); joints(t);
    }
    planting=false;
    for(string kind:{"stretch","zeroUV","density","joint"})require(planted[kind]>=10,"missed planted face");
    puts("planted: 10 each of pairs, backs, open rays, joint gaps, stretch, collapsed UV, density");
}
