// Inside fight. Swing the two bones about their own joints, keeping the
// elbow on the same side of the arm and a little bend even at full reach.
static void bend(Pose& p,int j,int last,V wrist,V pole,float weight,float extra=0) {
    const V base=p.p[j], upper=p.p[j+1]-base, lower=p.p[j+2]-p.p[j+1];
    const float a=upper.Length(), b=lower.Length()+extra;
    const V line=wrist-base, axis=along(line);
    const float d=std::clamp(line.Length(),std::max(a,b)*.68f,a+b-1.f);
    const float x=(d*d+a*a-b*b)/(2*d);
    const V elbow=axis*x+along(pole-axis*axis.Dot(pole),V::sAxisX())*std::sqrt(std::max(0.f,a*a-x*x));
    const Q q=Q::sFromTo(upper,elbow);
    pivot(p,j,last,Q::sIdentity().SLERP(q,weight));
    pivot(p,j+1,last,Q::sIdentity().SLERP(Q::sFromTo(q*lower,axis*d-elbow),weight));
}
static V palm_at(const Pose& p,int j) { return p.p[j+2]+along(p.p[j+3]-p.p[j+2])*39; }
static bool contact(Man& m,Swing k) {
    const float t=m.act.time*30-touch_tick[k];
    if (t < -6 || t > 6) return false;
    const V her(now->x,now->y,now->z), root=vec(m.base.now.p);
    const V delta=(her-root)*V(1,0,1), front=along(delta), side(front.GetZ(),0,-front.GetX());
    const auto yaw=m.base.now.yaw;
    if (front.Dot(V(std::sin(yaw),0,std::cos(yaw)))<.84f || delta.Length()<.48f*M) return false;
    const bool push=k==PushOff, stick=k==Stick;
    const float h=push?580.f:k==Hook?570.f:707.f;
    const V goal=her+V(0,h,0)-front*(push || k==Hook?67.f:49.f);
    const V tool=stick ? front*125+V(0,90,0) : V::sZero();
    const float w=ease(1-std::abs(t)/6);
    bool ok=true;
    for (int j=7;j<=15;j+=8) {
        if (!push && (j==7)!=(k==Jab)) continue;
        auto& p=m.pose;
        const V aim=goal+side*(push?(j==7?-52.f:52.f):0)-tool;
        const V pole=side*(j==7?-1.f:1.f)-V::sAxisY()*.9f;
        bend(p,j,j+6,aim,pole,w,39);
        const Q turn=Q::sFromTo(p.p[j+3]-p.p[j+2],along(p.p[j+2]-p.p[j+1]));
        pivot(p,j+2,j+6,Q::sIdentity().SLERP(turn,w));
        if ((palm_at(p,j)-aim).Length()>12) ok=false;
    }
    return ok;
}
bool meets(uint32_t id) {
    const auto* m=find(id);
    return m && m->touch;
}
static bool stance(const Track& t) {
    if (!t.round || !t.clip) return false;
    auto s=t.clip->name;
    return !strcmp(s,"guard") || !strcmp(s,"in_face") || !strcmp(s,"taunt");
}
// One shoe carries the weight. Bring the other under the moving hip.
static void step_guard(Man& m) {
    if (!stance(m.act) || m.blend<.21f) return;
    auto& p=m.pose;
    const float phase=std::fmod(m.age*3.8f,2.f);
    const Q yaw=Q::sRotation(V::sAxisY(),m.base.now.yaw);
    const V front=yaw*V::sAxisZ(),root=vec(m.base.now.p);
    const int planted=phase<1?22:26;
    const float f=phase-int(phase);
    V feet[2];
    float lower=0;
    for(int i=0;i<2;++i) {
        int j=22+4*i;
        V at=m.was.p[j+2];
        if (j!=planted) {
            const V next=root+yaw*V(i?91.f:-91.f,38,i?-53.f:53.f);
            at+=(next-at)*unit(.20f/(1-f));
            at.SetY(next.GetY()+27*std::sin(f*3.14159f));
        }
        feet[i]=at;
        const float len=(p.p[j+1]-p.p[j]).Length()+(p.p[j+2]-p.p[j+1]).Length();
        lower=std::max(lower,(p.p[j]-at).Length()-len+5);
    }
    for (auto& v:p.p) v.SetY(v.GetY()-std::min(65.f,lower*1.25f));
    for(int i=0;i<2;++i) {
        int j=22+4*i;
        const Q shoe=j==planted?m.was.q[j+2]:p.q[j+2];
        bend(p,j,j+3,feet[i],front,1);
        pivot(p,j+2,j+3,shoe*p.q[j+2].Conjugated());
    }
}
// The takes say nothing of the fingers. A fist to fight with, a grip round what he holds, flat to push, slap or give up, else loose.
static float closed(const Man& m) {
    if (!m.act.clip || m.b.phase==Falls || m.b.phase==Down || m.b.phase==OutCold || m.b.phase==Dead) return .27f;
    static const struct { const char* name; float k; } hands[]={{"guard",1},{"jab",1},{"cross",1},{"swing",1},{"kick",1},{"block",.9f},{"handbag",.62f},
        {"in_face",.8f},{"taunt",.6f},{"baton",.62f},{"flower",.62f},{"aim",.62f},{"fire",.62f},{"crouch_aim",.62f},{"reload",.55f},{"hand_in_hand",.42f},
        {"shove",.04f},{"slap",.03f},{"hands_up",.03f},{"surrender",.03f},{"plead",.1f},{"crawl",.05f},{"press",.08f},{"embrace",.12f}};
    for (const auto& h:hands) if (!strcmp(h.name,m.act.clip->name)) return h.k;
    return .2f;
}
static Pose handed(Pose p,float k) {
    for (int h:{9,17}) {
        const V line=p.p[h+1]-p.p[h], thumb=p.p[h+3]-p.p[h];
        const V palm=along(line.Cross(thumb)*(h==9?-1.f:1.f),V::sAxisY());
        const V axis=along(along(line).Cross(palm),V::sAxisX());
        const Q near_=Q::sRotation(axis,1.30f*k), far_=Q::sRotation(axis,1.52f*k);
        pivot(p,h+1,h+2,near_);
        pivot(p,h+2,h+2,far_);
        const V t=p.p[h+4]-p.p[h+3];
        if (t.LengthSq()>1) pivot(p,h+3,h+4,Q::sRotation(along(along(t).Cross(palm),axis),.62f*k));
    }
    return p;
}
bool crook(uint32_t id,float* at) {
    auto m=find(id);
    if (!m || !m->act.clip || strcmp(m->act.clip->name,"arm_in_arm")) return false;
    const auto& p=m->pose;
    put(at,p.p[16]+along(p.p[17]-p.p[16])*21+V(0,22,0));
    return true;
}
static void pair_pose(Man& m) {
    auto& t=m.act;
    if (!t.clip) return;
    const char* name=t.clip->name;
    const bool arm=!strcmp(name,"arm_in_arm"), hand=!strcmp(name,"hand_in_hand");
    const bool kiss=!strcmp(name,"cheek"), hug=!strcmp(name,"embrace"), rose=!strcmp(name,"flower");
    if (!arm && !hand && !kiss && !hug && !rose) return;
    auto& p=m.pose;
    const V root=vec(m.base.now.p), her(now->x,now->y,now->z);
    const Q yaw=Q::sRotation(V::sAxisY(),now->yaw);
    const V side=yaw*V::sAxisX(), front=yaw*V::sAxisZ();
    t.ahead=t.right=0;
    // The walk has its own stride. The recorded cheek take bows to a hand.
    if (arm || hand || kiss) {
        Person s=m.base;
        s.now.act=kiss?ActStand:ActWalk; s.now.manner=MannerPlain; s.now.beach=0;
        s.now.yaw=now->yaw+(kiss?3.14159265f:0);
        sample_pose(p,s);
    }
    if (kiss) {
        float f=ease(t.time/.8f)*ease((2.2f-t.time)/.65f);
        pivot(p,1,21,Q::sRotation(side,-.31f*f));
        pivot(p,4,5,Q::sRotation(front,-.24f*f));
    } else if (hug) {
        float f=ease(t.time/.8f)*ease((4.5f-t.time)/.8f);
        for(int j:{7,15}) {
            const V out=side*(j==7?1.f:-1.f);
            bend(p,j,j+6,her+out*69-front*50+V(0,538,0),out*2+V::sAxisY(),f);
        }
    } else {
        const V at=arm?root+yaw*V(116,480,155):hand?(root+her)*.5f+V(0,380,0)+front*34:
                       (root+her)*.5f+V(0,518,0)-side*42;
        const V pole=rose?-side-front:side*.22f-front*.72f;
        const float w=rose?ease(t.time/.74f)*ease((1.55f-t.time)/.45f):1.f;
        bend(p,15,21,at,pole-V::sAxisY(),w,39);
        pivot(p,17,21,Q::sIdentity().SLERP(Q::sFromTo(p.p[18]-p.p[17],p.p[17]-p.p[16]),w));
    }
}
