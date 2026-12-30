// Footprints swept along a line in the ground plane. The same lines feed
// the August audit. Units here are city units, including the radius.
namespace room {
enum Use { Timber, Steps, Watch, Boat, Winch, Outfall, Tap, Cloth, ScreenPost, Seat,
           Tower, Rack, Pony, Standing, Reclining, Sitting, Digging, Fishing, Bathing, Walking, Couple };
struct Line {
    V3 a,b;
    float radius;
    Use kind;
    int party;
};
int party;
Line lines[768];
int count;
struct Row { int n,ix[224]; };
Row rows[64];
int row(float z) {return std::clamp(int(z/2048),0,63);}
void add(Line a) {
    if(count>=768) return;
    lines[count]=a;
    int end=row(std::max(a.a.z,a.b.z)+a.radius);
    for(int i=row(std::min(a.a.z,a.b.z)-a.radius);i<=end;i++) {
        auto& r=rows[i];
        if(r.n<224) r.ix[r.n++]=count;
    }
    ++count;
}
Line span(V3 p,float yaw,float half,float radius,Use kind) {
    V3 arm=along(yaw)*half;
    return {p-arm,p+arm,radius,kind,party};
}
float dot2(V3 a,V3 b) {return a.x*b.x+a.z*b.z;}
float square(V3 p,V3 a,V3 d) {
    V3 v=p-a;
    float q=dot2(d,d);
    if(q>0) v=v-d*std::clamp(dot2(v,d)/q,0.f,1.f);
    return dot2(v,v);
}
float separation(const Line& a,const Line& b) {
    V3 d=a.b-a.a,e=b.b-b.a;
    if(dot2(d,d)==0) return square(a.a,b.a,e);
    if(dot2(e,e)==0) return square(b.a,a.a,d);
    V3 v=b.a-a.a;
    float cross=d.x*e.z-d.z*e.x;
    if(std::abs(cross)>.001f) {
        float t=(v.x*e.z-v.z*e.x)/cross, u=(v.x*d.z-v.z*d.x)/cross;
        if(t>=0 && u>=0 && t<=1 && u<=1) return 0;
    }
    return std::min(std::min(square(a.a,b.a,e),square(a.b,b.a,e)),
                    std::min(square(b.a,a.a,d),square(b.b,a.a,d)));
}
bool overlap(const Line& a,const Line& b) {
    float r=a.radius+b.radius;
    if (std::min(a.a.x,a.b.x)>std::max(b.a.x,b.b.x)+r || std::min(b.a.x,b.b.x)>std::max(a.a.x,a.b.x)+r ||
        std::min(a.a.z,a.b.z)>std::max(b.a.z,b.b.z)+r || std::min(b.a.z,b.b.z)>std::max(a.a.z,a.b.z)+r) return false;
    return separation(a,b)<r*r;
}
bool clear(const Line& a,float clothGap=0) {
    Line apron=a;
    apron.radius=std::max(apron.radius,clothGap);
    int end=row(std::max(a.a.z,a.b.z)+apron.radius);
    for(int i=row(std::min(a.a.z,a.b.z)-apron.radius);i<=end;i++)
        for(int j=0;j<rows[i].n;j++) {
            const auto& b=lines[rows[i].ix[j]];
            if(overlap(b.kind==Cloth ? apron : a,b)) return false;
        }
    return true;
}
void reset() {
    party=-1; count=0;
    for(auto& r:rows) r.n=0;
    auto flat=[](UV a){return V3{a.u*B,0,a.v*B};};
    for(int j=0;j<7;j++)
        add({flat(beach::groyne(j,0)),flat(beach::groyne(j,1)),150,Timber,-1});
    // m13b beach_plan and front4. The walking lane is between the two cheeks.
    for(float v:{26.f,44.f,58.f}) {
        float angle=east+std::atan((beach::wall(v+2)-beach::wall(v-2))*.25f);
        float end=v==26 ? 6.98f : v==44 ? 6.18f : 5.16f;
        for(float side:{-1.f,1.f}) {
            V3 foot=flat({beach::wall(v),v})+along(angle+east)*(side*645);
            add({foot,foot+along(angle)*(end*B),54,Steps,-1});
        }
    }
    for(UV p:{UV{337.508f,24.7074f},UV{337.8615f,42.4149f},UV{338.8647f,56.391f}})
        add(span(flat(p),0,40,96,Tap));
    // Keep out of the lookout's braces and of the ladder below the landing.
    add(span(flat({342,26}),0,338,1044,Watch));
    add(span(flat({346,8}),east-.16f,2470,1010,Boat));
    add(span(flat({347,28}),.178f,2460,917,Boat));
    constexpr UV boats[]={{339,66},{340.1f,67.5f},{339.5f,69},{340.6f,72.6f},{341.8f,74}};
    constexpr float trim[]={-.13f,.08f,.18f,-.04f,-.21f};
    for(int i=0;i<5;i++) add(span(flat(boats[i]),east-trim[i],720,407,Boat));
    add(span(flat({337.85f,71}),east,130,397,Winch));
    add(span(flat({beach::wall(52.75f)+1.12f,52.75f}),east+.13f,968,597,Outfall));
}
}
