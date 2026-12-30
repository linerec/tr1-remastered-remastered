// Two returns at most. Between bursts use the walkers' own short paths to a low wall or car.
struct Guard {
    uint32_t id=minds::kNobody;
    int left=9;
    float wait=0, x=0, z=0, lift=0;
    bool cover=false;
} guards[2];
constexpr int coverAt=minds::kDutyAt+0x7f00;
bool armed(const walkers::Walker& w,int stars) {
    if(!w.id || !upright(w)) return false;
    if(stars>=4 && minds::sent_for(w.id)==minds::Constable && (watch::busy_with(w.id) || w.work_clothes)) return true;
    return her->armed && (w.id*2654435761u)%17==0 && fighting(w.id);
}
bool blocked(const float* p,const float* to) {
    if(cityphys::ray(p,to).hit) return true;
    float d[3]; float t=towards(d,p,to);
    return city::traffic_ray(p,d,t)>=0;
}
void shelter(Guard& g,int slot,const walkers::Pose& a,const float* enemy) {
    g.cover=false;
    for(float side:{0.f,1.f,-1.f,2.f,-2.f}) {
        float q[]={a.x+M*side*std::cos(a.yaw),a.y+.63f*M,a.z-M*side*std::sin(a.yaw)};
        if(!blocked(q,enemy)) continue;
        q[1]+=M*.85f;
        if(blocked(q,enemy) || !city::life_can(slot,q[0],q[2])) continue;
        g.cover=true; g.x=q[0]; g.z=q[2]; break;
    }
}
void return_fire(float dt) {
    Fleck guns[2]{};
    int count=0;
    const int stars=hunted();
    const float enemy[]={her->x,her->y+490,her->z};
    static float check=0;
    check-=dt;
    if(check<=0 && (stars>=4 || her->armed) && !her->busy) {
        check=.18f;
        for(int i=0;i<minds::first_indoor();++i) {
            if(guards[0].id!=minds::kNobody && guards[1].id!=minds::kNobody) break;
            const auto& w=minds::body(i);
            if(w.doing==walkers::Away || w.id==guards[0].id || w.id==guards[1].id ||
               std::hypot(w.now.x-her->x,w.now.z-her->z)>30*M || !armed(w,stars)) continue;
            const float p[]={w.now.x,w.now.y+630,w.now.z};
            if(blocked(p,enemy)) continue;
            auto& g=guards[guards[0].id!=minds::kNobody];
            g.id=w.id; g.wait=.50f+roll()*.46f;
            does(g.id,"aim");
            city::life_waits(w.id,enemy[0]+X,enemy[2]+Z,g.wait);
        }
    }
    for(auto& g:guards) {
        if(g.id==minds::kNobody) continue;
        const int slot=minds::slot_of(g.id);
        if(slot<0 || her->busy || her->room>=0 || !armed(minds::body(slot),stars)) { g={}; continue; }
        const auto& a=minds::body(slot).now;
        const float dx=her->x-a.x,dz=her->z-a.z, range=std::hypot(dx,dz);
        if(range>37*M || range<M) { g={}; continue; }
        g.lift*=std::exp(-18*dt);
        float p[]={a.x,a.y+600,a.z}, d[3];
        const bool fist=hand(g.id,true,p);
        if(fist) {
            auto& gun=guns[count++];
            std::copy(p,p+3,gun.p); gun.kind=7;
            towards(gun.axis,p,enemy);
            gun.axis[1]=!g.left?.65f:gun.axis[1]+g.lift;
            point(p,p,gun.axis,62); p[1]+=15;
        }
        if(still(g.id)) continue;
        if(!g.left && g.wait>1.07f && g.wait-dt<=1.07f) citysound::play("reload_mag_in",p,.83f);
        if((g.wait-=dt)>0) continue;
        if(g.cover) {
            g.cover=false;
            if(g.left) { g.wait=.46f; continue; }
        }
        if(!g.left) {
            citysound::play("reload_slide",p,.66f);
            does(g.id,"aim"); g.left=9; g.wait=.44f; continue;
        }
        if(blocked(p,enemy) || dx*std::sin(a.yaw)+dz*std::cos(a.yaw)<.68f*range) {
            city::life_waits(g.id,enemy[0]+X,enemy[2]+Z,.4f);
            g.wait=.21f; continue;
        }
        towards(d,p,enemy);
        if(g.left%3==0) does(g.id,"fire");
        shoot(g.id,ServicePistol,p,d,1.38f);
        g.lift=.14f;
        if(fist) guns[count-1].axis[1]+=g.lift;
        --g.left;
        g.wait=.17f;
        if(g.left%3==0) {
            if(!g.left) citysound::play("reload_mag_out",p,.87f);
            g.wait=g.left?.64f+roll()*.49f:1.67f;
            shelter(g,slot,a,enemy);
            if(!g.left) does(g.id,"reload");
            else if(g.cover) does(g.id,"crouch_aim");
        }
    }
    std::lock_guard<std::mutex> lock(fxGate);
    std::copy_n(guns,count,sidearms); drawn=count;
}
