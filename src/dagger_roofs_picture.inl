// DAGGER roofs. All modelling in fit_d_roofs. A brass pin through each
// overlapping scale, the first bound to the rod and the other twelve free.
struct Picture {
    Person cast[4]{};
    Moving prop[32]{};
    GuestLamp lamp{};
    int n=0,count=0;
    void add(int mesh,Point p,float turn,float scale=1,float pitch=0) {
        if (mesh<0 || n>=32) return;
        auto& a=prop[n++];
        a.mesh=unsigned(mesh); a.tint=0xffffffff; a.scale=scale;
        copy(a.p,p);
        float s=std::sin(turn*.5f), c=std::cos(turn*.5f);
        a.q[0]=c*std::sin(pitch*.5f); a.q[1]=s*std::cos(pitch*.5f);
        a.q[2]=-s*std::sin(pitch*.5f); a.q[3]=c*std::cos(pitch*.5f);
    }
    void glow(Point p,float power,float r,float g,float b,float reach) {
        lamp={{p.x-180*block,2560-p.y,p.z+488*block},reach*m,{r,g,b},-power,false,{}};
    }
};
Picture last,shown;
std::mutex lock;
struct Art {
    int head=-1,hide=-1,chip=-1,paper=-1,wrap=-1,post=-1,boat=-1;
    void load() {
        head=prop("roofs_head"); hide=prop("roofs_hide"); chip=prop("roofs_scale");
        paper=prop("roofs_paper"); wrap=prop("roofs_coat"); post=prop("bollard_quay");
        boat=prop("pilot");
    }
} art;
// Same reflection as city_body. Walk the recorded right arm back to its root.
// The hand moves the rod. Nobody has to pose his arm for the puppet.
Point cross(Point a,Point b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
Point grip(const Runner& a,float time,Point f,Point side) {
    Take t{};
    float seconds=0;
    if (!sample(a.body,time,nullptr,0,t,seconds)) return a.pos+side*145+f*185+Point{0,445,0};
    Point p{};
    for (int j:{18,17,16,15,14,3,2,1,0}) {
        const auto& q=t.turn[j];
        Point axis{q.x,-q.y,-q.z};
        p=p+cross(axis,cross(axis,p)+p*q.w)*2;
        const auto& off=j?t.off[j]:t.hips;
        p=p+Point{-off.x,off.y,off.z}*(j==18?.65f:1.f);
    }
    return a.pos+(side*p.x+f*p.z+Point{0,p.y+t.lift,0})*t.scale;
}
void dragon(Chase& c,const Input& in,Picture& picture) {
    auto& a=c.man[0];
    float turn=a.body.now.yaw;
    Point f=ahead(turn), side{f.z,0,-f.x};
    const float time=c.age/30.f;
    Point p=grip(a,time,f,side)+Point{0,373,0}+f*44;
    if (c.ending) { p=at(405.27f,184.16f,396); turn=pi*.5f; f=ahead(turn); side={0,0,-1}; }
    if (c.down) {
        p=c.drop+Point{0,125,0}; turn=0;
        f=ahead(turn); side={1,0,0};
        if (c.taken && c.touch>0) p=p+(in.feet+Point{0,470,0}-p)*limit((1-c.touch/42.f-.3f)/.7f,0,1);
    }
    const float run=c.down || c.ending?0:a.speed;
    const float size=c.down?.66f:1.15f;
    const float spacing=119*size;
    auto& t=c.tail;
    auto& v=c.velocity;
    if (c.age==1 || length(t[0]-p)>900 || (c.down && t[0].y>p.y+201))
        for (int j=1;j<=12;++j) { t[j]=p-ahead(turn)*(spacing*j); v[j]={}; }
    t[0]=p;
    Point tangent=f*(-1);
    for (int j=1;j<=12;++j) {
        Point old=t[j];
        float wave=std::sin(time*(7+in.wind*3)-.79f*j);
        Point pull=c.down?Point{0,-4,0}:side*(wave*(2+in.wind*3))+Point{0,run*.74f-3.6f+2*wave,0}-f*(run*.53f);
        Point q=old+v[j]*.86f+pull;
        float bottom=c.down?c.drop.y+61:a.pos.y+130;
        q.y=(std::max)(q.y,bottom);
        // Brass washers stop one joint folding back through the next. The
        // leather keeps its curl as it rounds a corner or drops to the stones.
        Point aft=f*(-1);
        Point strain=unit(q-t[j-1]);
        float bend=std::sin(.58f*j+time*5);
        Point rest=c.down?unit(aft+side*(.68f*std::sin(.54f*j))):
            unit(aft+side*(wave*.39f)+Point{0,bend*.39f+.085f*(run-3),0});
        Point axis=unit(strain*.34f+tangent*.29f+rest*.57f);
        if (c.down) axis=unit(Point{axis.x,limit((bottom-t[j-1].y)/spacing,-.25f,.25f),axis.z});
        tangent=axis;
        t[j]=t[j-1]+axis*spacing;
        v[j]=t[j]-old;
        // laid() in the mesh shader reflects Kit's z before the rotation.
        picture.add(art.hide,t[j-1],yaw(axis)+pi,size,std::asin(limit(axis.y,-1,1)));
    }
    picture.add(art.head,p,turn+.16f*std::sin(time*4),size);
    picture.glow(p,1.9f,1,.42f,.09f,3.7f);
}
struct Witness { float u,v,h,turn; const char* kind; };
constexpr Witness witness[]={
    {397,84,477,-1.5f,"man"},{332.5f,89,0,.43f,"woman"},{338,100,0,.3f,"woman"},
    {347,139,0,.13f,"docker"},{352,152.55f,0,1.56f,"docker"},{406.12f,183.12f,0,-.74f,"man"}
};
void show(Chase& c,const Input& in) {
    if (c.age==1 || (art.head<0 && c.age%90==0)) art.load();
    Picture frame;
    const auto p=in.feet;
    if (c.ending<565) for (auto& man:c.man)
        if (length(man.pos-p)<115*m) frame.cast[frame.count++]=man.body;
    if ((!c.taken || c.touch>0) && length((c.down?c.drop:c.man[0].pos)-p)<110*m)
        dragon(c,in,frame);
    if (c.ending>22 && !c.down) {
        auto& holder=c.man[1];
        Point f=ahead(holder.body.now.yaw), side{f.z,0,-f.x};
        Point corner=grip(holder,c.age/30.f,f,side);
        frame.add(art.paper,corner+side*118+f*17+Point{0,-66,0},pi*.5f-.18f);
    }
    if (c.down && !c.taken && length(c.drop-p)<65*m)
        frame.add(art.paper,c.drop+Point{156,9,-105},.36f,1,pi*.5f);
    if (c.flash) frame.glow(c.man[0].pos+Point{100,652,0},3.8f*c.flash,1,1,1,11);
    if (length(home-p)<120*m) {
        if (c.ending<565) frame.add(art.boat,at(405.07f,188.16f,-2560)+Point{0,0,c.sail()},-pi*.5f);
        frame.add(art.post,coat,0,.86f);
        if (c.ending>18 && (!c.coatTaken || c.touch<-17)) {
            frame.add(art.wrap,coat,.18f,1.42f);
            if (c.taken && !c.touch) frame.glow(coat+Point{0,410,-180},1.2f,1,.59f,.26f,2.5f);
        }
    }
    for (int i=0;i<6;++i) {
        const auto& w=witness[i];
        Point q=at(w.u,w.v,w.h);
        if (length(q-p)>36*m || i>c.part) continue;
        Actor by;
        by.begin(q,w.kind,111+i,w.turn);
        bool point=c.miss>75 || length(p-q)<10*m;
        by.play(q,w.turn,in.armed?ActCower:point?(i==2?ActTalkAngry:ActPoint):ActLookUp);
        by.body.now.since=(c.age%140)/30.f;
        by.body.was=by.body.now;
        if (frame.count<4) frame.cast[frame.count++]=by.body;
        if (art.chip>=0 && i<5 && c.part>=i+1) {
            frame.add(art.chip,q+ahead(w.turn)*320+Point{0,13,0},0,1.65f);
            auto& chip=frame.prop[frame.n-1];
            chip.q[2]=.707107f; chip.q[3]=.707107f;
        }
    }
    const std::lock_guard<std::mutex> guard(lock);
    last=shown; shown=frame;
}
