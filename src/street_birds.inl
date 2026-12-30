template<class F> float pose_bird(int kind, V3 p, float yaw, float air, float bank, float flap,
                                  float stride, float pick, float seed, float time, bool chip, F emit) {
    const float size = (kind==Gull ? 1.62f : kind==Dove ? 1.06f : .52f)*(1+.08f*std::sin(seed));
    const uint32_t tint = kind==Dove ? (std::sin(seed*5)>.6f ? 0xC7C2CF : 0xF4F6FF) : 0xFFFFFF;
    const Mat m = ry(yaw)*rz(bank)*scale(size);
    const float nod = std::sin(stride), step = std::abs(nod);
    emit(kind,p,m*rx(.21f*air+.28f*pick-.05f*step),tint);
    const Mat head = m*move({0,49-12*pick+3*step,24+6*step})*ry(.44f*std::sin(3*time+seed)*(1-air)*(1-pick))
        *rx(1.76f*pick+.74f*air);
    emit(kind+1,p,head,tint);
    if (chip) emit(Block,p,head*move({0,29,45})*rz(.22f)*scale(31,5,6),0xF0BB59);
    for (float side : {-1.f,1.f}) {
        if (air<.96f) emit(kind+3,p,m*move({side*9,step*8*(side*nod>0)+15*air,side*nod*12-19*air}),0xFFFFFF);
        if (air>.01f) emit(kind+2,p,m*scale(side,1,1)*move({16,58,0})*rz(flap)*scale(air,1,1),tint);
    }
    return size;
}
// A pigeon keeps its head fixed for part of a stride, then brings it forward all at once.
void bird(int kind, V3 p, float yaw, float air, float bank, float flap, float stride, float pick, float seed, bool chip = false) {
    if (fade(p)<=0 || outside(p,2120)) return;
    const float size = pose_bird(kind,p,yaw,air,bank,flap,stride,pick,seed,st.t,chip,
        [](int id,V3 at,const Mat& r,uint32_t rgb){ put(id,at,r,rgb); });
    if (air<1 && flat(p-st.eye)<sq(30*M)) put(Shadow,p+V3{0,5,0},ry(yaw)*scale(47*size,1,77*size),0,.55f*(1-air));
}
V3 avoid(V3 p, const std::vector<city::Person>& crowd) {
    V3 best = p-st.her.feet;
    float d = std::min(flat(best),sq(585));
    for (const auto& q : crowd) {
        const V3 a = p-point(q.now.p);
        if (flat(a)<d && std::abs(a.y)<400) { best=a; d=flat(a); }
    }
    return best*(ease(1-d/sq(585))*305/std::sqrt(2400+d));
}
void flock(int j, const city::View& v, bool shot_now, const std::vector<city::Person>& crowd, const std::vector<city::Moving>& list) {
    Flight& f = st.flock[j];
    const Patch& area = patches[j];
    const V3 centre = f.perch(area);
    if (flat(st.eye-centre)>sq(68*M)) return;
    const float range = flat(centre-st.her.feet);
    bool start = (range<sq(2.1f*M)) || (st.her.brisk && range<sq(4.8f*M)) || (shot_now && range<sq(17*M));
    for (const auto& m : list) if (m.mesh<st.roof.size() && st.roof[m.mesh] && flat(centre-point(m.p))<sq(5.4f*M)) start = true;
    if (f.startle(v.seconds,start)) noise("wings",ground(centre),.69f);
    const V3 dest = f.perch(area), src = f.other ? area.a : area.b;
    if (beat(phase(v.seconds+j*7.3,21))) noise("pigeon_town",ground(dest),.23f);
    for (int i=0;i<area.n;++i) {
        const float seed = float(1+i+j*23)+float(v.day%7)*.31f;
        const float age = float(v.seconds-f.start)-.045f*(1+std::sin(seed*7));
        const float k = clip(age/(5.6f+.35f*std::cos(seed)));
        const float air = spread(k);
        const float a = i*2.4f+j, r = 79+181*std::sqrt(float(i));
        const float t = phase(v.seconds+seed*9,9), walk = ease(t/2.1f)-ease((t-4.5f)/2.1f);
        const float yaw = a+2.45f+pi*(ease((t-3.7f)*1.5f)-ease((t-8.1f)*1.5f));
        const V3 offset = forward(a)*r+forward(a+2.45f)*(walk*258-129);
        V3 p = ground(lerp(src,dest,k)+offset,3);
        const V3 away = avoid(p,crowd);
        const float aside = clip(flat(away)/34000);
        p = ground(p+away*(1-air),3);
        float face = turn(yaw,bearing(away),aside), bank = 0;
        if (k>0 && k<1) {
            const V3 from = ground(src+offset,3), to = ground(dest+offset,3);
            p = circuit(from,to,k,seed)+away*(1-air);
            const V3 next = circuit(from,to,k+.002f,seed);
            face = turn(face,bearing(next-p+away*(1-air)),air);
            bank = roll(k);
        }
        const float peck = ease((std::sin(seed+st.t*7)-.1f)*1.4f)*(1-4*walk*(1-walk))*(1-aside)*(1-air);
        bird(Dove,p,face,air,bank,flap(k,st.t,seed),
            (walk*6*pi+aside*st.t*14)*(1-air),peck,seed);
    }
}
void gulls() {
    const V3 post = {203.386f*B,2849,275.991f*B}, bin = {204.077f*B,960,274.909f*B};
    const float yaw = bearing(st.breeze*(-1)), t = phase(st.last,39);
    const float glide = ease((t-4)/3)-ease((t-9)/3), air = ease((t-4)*3)*ease((7-t)*3)+ease((t-9)*3)*ease((12-t)*3);
    V3 p = lerp(post,bin,glide);
    p.x -= 1140*std::sin(glide*pi);
    p.y += 260*std::sin(glide*pi);
    const float pick = ease((t-7.6f)*2.5f)-ease((t-8)*2.5f);
    const float face = turn(yaw,1.57f,ease((t-5)*.65f)-ease((t-8.5f)*1.6f));
    bird(Gull,p,turn(face,t<7 ? -1.7f+3.7f*glide : .9f-2.7f*glide,air),air,.35f*air,
        flap(t<6 ? .5f : 1.f,st.t,4,true),0,pick,4,t>=8 && t<13);
    if (t<8) put(Block,bin+V3{68,9,0},scale(35,8,9),0xEDB43E);
    if (beat(t-3.3f)) noise("gull_mew",post,.39f);
    bird(Gull,{199.713f*B,2383,268.741f*B},yaw,0,0,0,0,0,9);
    bird(Gull,{195.920f*B,6259,271.441f*B},yaw+.12f,0,0,0,0,0,8);
}
void birds(const city::View& v, bool shot_now, const std::vector<city::Person>& crowd, const std::vector<city::Moving>& props) {
    gulls();
    if (st.daylight<=0) return;
    const size_t first = st.things.size();
    for (int j=0;j<3;++j) flock(j,v,shot_now,crowd,props);
    for (int i=0;i<5;++i) {
        const float a = float(i)*2.4f, t = phase(st.last+a,3.4f);
        V3 p = ground(uv(197.36f,265.31f)+forward(a)*(425+163*(ease(t*4)-ease((t-1.5f)*4))));
        const float hop = std::abs(std::sin(pi*4*t))*(t<.25f || (t>1.5f && t<1.75f));
        p = ground(p+avoid(p,crowd),hop*58+2);
        bird(Sparrow,p,a+pi*ease((t-1)*4),0,0,0,0,ease(std::sin(13*t)),a);
        if (!i && beat(phase(st.last,15))) noise("sparrow",p,.34f);
    }
    if (st.daylight<1) for (size_t i=first;i<st.things.size();++i) st.things[i].tint[3]*=st.daylight;
}
