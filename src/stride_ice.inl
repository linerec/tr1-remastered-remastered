// JOY winter. Included in stride. Direction under the boots and direction
// of travel part company. A pull straight back sets both edges across the run.
constexpr int ice=7;
struct Glide {
    float face=0, shake=0;
    bool on=false;
    int strides=0;
};
template<class S> inline void skate(S& s,const Input& i,Wish& w,bool moving) {
    auto& g=s.glide;
    float course=std::atan2(s.x,s.z);
    if (!g.on) { g={course,0,true}; s.stopping=0; }
    const float old=s.v;
    s.turn=0; s.pivot=s.cut=0;
    g.shake*=.8f;
    if (moving) {
        const float aim=std::atan2(i.x,i.z);
        const float error=std::remainder(aim-course,6.2831853f);
        const float limit=4.1f/std::fmax(15.f,old);
        const auto trim=[](float a,float b) { return std::fmax(-b,std::fmin(b,a)); };
        g.face+=trim(std::remainder(aim-g.face,6.2831853f),.38f);
        const float top=i.walk?26.f:i.dash?47.f*i.factor:47.f;
        s.stopping=0;
        if (old<7) {
            course=g.face=aim;
            s.v=std::fmin(top,old+14);
        } else {
            const bool back=std::fabs(error)>2.55f;
            if (!back) course+=trim(error,limit);
            s.turn=trim(error,.45f);
            s.v=back?old-3.6f:old+trim(top-old,top<old?(i.walk?2.8f:.48f):3.7f);
            if (old>64 && std::fabs(error)>1.1f) g.shake=1;
        }
    } else if (old>0) {
        if (!s.stopping) {
            s.brake=old;
            s.duration=s.stopping=int(std::ceil(old/1.85f))+6;
        }
        const float f=float(--s.stopping)/s.duration;
        s.v=s.brake*f*(2-f);
    }
    s.x=std::sin(course); s.z=std::cos(course);
    s.push=s.v-old;
    if (g.strides) --g.strides;
    if (s.push>1 && !g.strides) g.strides=40;
    if (!moving) g.strides=0;
    w.speed=s.v; w.dx=s.v*s.x; w.dz=s.v*s.z;
}
