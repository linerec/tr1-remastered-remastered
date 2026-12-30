// Included by stage_game.inl. The levers go down with her hand, as those of the original levels do. The frames are measured from
// the clips themselves (fit/switch_hand.py): where the fist closes, how far it has come every third frame, where it opens.
struct Clip62 {
    int state,frames,grab,start,end,release;
    const float* way;               // of the stroke, every third frame from start to end. Null: smooth
};
constexpr float kPull62[]={0,.02f,.14f,.39f,.67f,.90f,1};
constexpr float kLift62[]={0,.17f,.41f,.70f,.87f,.98f,1};
constexpr float kDive62[]={0,.02f,.06f,.16f,.31f,.55f,.84f,.97f,1};
constexpr Clip62 kClips62[]={
    {40,44,12,18,36,39,kPull62}, {41,45,10,18,36,38,kLift62}, {40,145,51,57,81,84,kDive62},
    {40,44,11,13,17,20,nullptr}, {43,108,45,51,66,74,nullptr}};
enum { Pull62, Lift62, Dive62, Press62, Token62 };

float smooth62(float t) { t=std::clamp(t,0.f,1.f); return t*t*(3-2*t); }
float way62(const Clip62& c,float f) {
    if (f<=c.start) return 0;
    if (f>=c.end) return 1;
    if (!c.way) return smooth62((f-c.start)/(c.end-c.start));
    const float x=(f-c.start)/3;
    const int k=int(x);
    return c.way[k]+(c.way[k+1]-c.way[k])*(x-k);
}
wild::P turned62(wild::P p,float yaw) {
    const float c=cosf(yaw),s=sinf(yaw);
    return {c*p.x+s*p.z,p.y,c*p.z-s*p.x};
}
// Where the palm lies on the handle, in metres of the room.
wild::P grip62(const Fixture& f,const st::Row& a,float t) {
    if (!f.arm) {                   // the token in its machine: a quarter turn
        const float w=kPi*.5f*t;
        const auto p=turned62({-.15f*sinf(w),1.117f-.15f*cosf(w),.377f},a.p.yaw);
        return {a.p.x+p.x,a.p.y+p.y,a.p.z+p.z};
    }
    const auto& w=*f.arm;
    const auto p=w.a+(w.b-w.a)*t;
    auto q=f.palm;
    if (w.kind==wild::Turn) {
        const float n=w.angle*t,c=cosf(n),s=sinf(n);
        const auto& x=w.axis;
        const float d=(x.x*q.x+x.y*q.y+x.z*q.z)*(1-c);
        q={q.x*c+(x.y*q.z-x.z*q.y)*s+x.x*d,q.y*c+(x.z*q.x-x.x*q.z)*s+x.y*d,q.z*c+(x.x*q.y-x.y*q.x)*s+x.z*d};
    }
    return p+turned62(q,w.yaw);
}
void levers62(st::Run& r) {
    for (int i=0;i<int(r.book.rows.size());++i) {
        const auto& a=r.book.rows[i];
        if (a.kind!=st::Kind::Use) continue;
        const bool signal=a.name=="kc_signal";
        if (!signal && a.name.compare(0,3,"sw_")) continue;
        auto& f=game62.props[i];
        float best=.8f;
        size_t n=0;
        const auto* works=g.file->get<wild::Row>("WORK",n);
        for (int j:r.book.rooms[a.room].rows) {
            const auto& b=r.book.rows[j];
            if (b.kind!=st::Kind::Work || (signal ? b.name!="kc_signal" : b.name.compare(0,3,"ka_")!=0)) continue;
            const auto& w=works[b.source];
            const float d=sqrtf((w.a.x-a.p.x)*(w.a.x-a.p.x)+(w.a.y-a.p.y)*(w.a.y-a.p.y)+(w.a.z-a.p.z)*(w.a.z-a.p.z));
            if (d<best) { best=d; f.arm=&w; f.slot=signal?-1:j; }
        }
        if (!f.arm) continue;
        f.palm=signal ? wild::P{0,.74f,.31f} : (f.arm->lo+f.arm->hi)*.5f;
        f.spring=f.arm->kind==wild::Slide;
    }
}
// The place in front of a handle from which the whole stroke lies within her arm, and the way she faces there.
wild::P place62(const Fixture& f,const st::Row& a,bool swim,float& yaw) {
    yaw=f.arm ? f.arm->yaw : a.p.yaw;
    const wild::P o=f.arm ? f.arm->a : wild::P{a.p.x,a.p.y,a.p.z};
    float low=9,high=-9,x=0,y=0;
    for (int k=0;k<5;++k) {
        const auto p=turned62(grip62(f,a,k*.25f)-o,-yaw);
        low=(std::min)(low,p.z); high=(std::max)(high,p.z);
        x+=p.x*.2f; y+=p.y*.2f;
    }
    // Her arm is 51 cm long and her shoulder 1.4 m up: any further off and a low handle is out of her reach.
    const float off=swim ? high+.70f : (std::max)(.32f,(std::min)(high+.13f,low+.55f));
    x-=.05f;                                // it is the right hand
    if (!swim && high-low>.6f) x-=.12f;     // pushed past her side
    auto p=o+turned62({x,0,off},yaw);
    p.y=o.y+y-.075f;
    return p;
}
// She steps up to it: at a walk, along the floor, never through anything. True once there, or as near as it goes.
bool settle62(uint8_t* item,wild::P to,float face,bool swim) {
    auto& m=game62;
    const auto& h=*g.room[g.here].house;
    auto* pos=&at<int32_t>(item,tr1::ITEM_POS_X);
    const V3 was{pos[0]-kX0,kY0-pos[1],pos[2]-kZ0};
    const auto want=outside(h,{to.x,to.y,to.z});
    V3 d{want.x-was.x,swim?want.y-was.y:0,want.z-was.z};
    const float away=sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
    bool there=away<14 || m.blocked>5;
    if (!there) {
        const float most=(std::min)(1.f,(swim?17.f:23.f)/away);
        const V3 next{was.x+d.x*most,was.y+d.y*most,was.z+d.z*most};
        bool sound=true;
        if (!swim) sound=fabsf(cityphys::under(want.x,was.y+60,want.z,110,30).y-was.y)<96;
        cityphys::Walk w;
        w.who=-1;
        if (swim) { w.radius=80; w.height=170; w.climb=0; }
        const float drop=swim?85.f:0.f;
        w.from[0]=was.x; w.from[1]=was.y-drop; w.from[2]=was.z;
        w.to[0]=next.x; w.to[1]=next.y-drop; w.to[2]=next.z;
        const auto s=sound ? cityphys::slide(w) : cityphys::Stand{};
        const float gone=sound && !s.stuck ? hypotf(s.pos[0]-was.x,s.pos[2]-was.z) : 0;
        if (gone+fabsf(next.y-was.y)<3) ++m.blocked;
        else {
            pos[0]=int32_t(lroundf(s.pos[0]+kX0)); pos[2]=int32_t(lroundf(s.pos[2]+kZ0));
            if (swim) pos[1]=int32_t(lroundf(kY0-next.y));
        }
    }
    auto& turn=at<int16_t>(item,tr1::ITEM_ROT_Y);
    const int left=int16_t(int(street_yaw(h,face)*32768/kPi)-turn);
    turn=int16_t(turn+std::clamp(left,-1500,1500));
    if (swim) { auto& pitch=at<int16_t>(item,tr1::ITEM_ROT_X); pitch=int16_t(pitch*3/4); }
    return there && abs(left)<=1500;
}
void loose62() { palm::hold({},0); }
void hand62(const Fixture& f,const st::Row& a,float t,float weight) {
    const auto p=grip62(f,a,t);
    const auto q=outside(*g.room[g.here].house,{p.x,p.y,p.z});
    palm::hold({q.x+kX0,kY0-q.y,q.z+kZ0},weight);
}
