// JOY q_folk. Leave one spare place for someone coming in. The next people
// take a wider line, including on the way into a station or market.
void Walkers::leave_room(const Scene& w) {
    crowd::Body near_[64];
    const bool run=view_.running();
    const int count=bodies(w.px,w.pz,(run ? 7.9f : 5.f)*M,near_,64);
    const int keep=view_.still() ? 4 : 3;
    for (int i=0;i<count;++i) {
        Man& m=men_[near_[i].who];
        m.outer=i>=keep;
        // Two people abreast meeting her: each keeps the outside of
        // the pair. Resolve ties between people in single file by ID.
        m.partner_side=0;
        if (run || m.bend.left>0) continue;
        const auto& b=near_[i];
        const auto f=crowd::ahead_of(b.yaw), r=crowd::right_of(f);
        const crowd::V2 to{w.px-b.x,w.pz-b.z};
        if (crowd::dot(f,to)<=0 || fabsf(crowd::dot(to,r))>1.2f*M) continue;
        for (int j=0;j<count;++j) {
            if (j==i) continue;
            const auto& a=near_[j];
            const crowd::V2 delta{a.x-b.x,a.z-b.z};
            if (crowd::dot(delta,delta)>1.7f*M*1.7f*M || crowd::dot(f,crowd::ahead_of(a.yaw))<.7f) continue;
            float off=crowd::dot(delta,r);
            m.partner_side=fabsf(off)>.06f ? copysignf(1.f,-off) : i<j ? 1.f : -1.f;
            break;
        }
    }
}
void Walkers::pass_step(Man& m,int me,const Scene& w,float dt) {
    using crowd::V2;
    m.kerb_check=(std::max)(0.f,m.kerb_check-dt);
    if (!on_his_feet(m.doing) || m.leapt || m.fear>0 || m.by.hit || m.by.touch ||
        (m.goal && m.look==minds::LookLara && m.at>=minds::kDutyAt)) return;
    V2 p{(m.ox-w.px)/M,(m.oz-w.pz)/M};
    float d=crowd::size(p);
    const bool run=view_.running();
    if (run) {
        // Let the original contact solver handle a direct run into someone.
        // Only the extra people farther up the street make room in advance.
        if (!m.outer || d<1.2f || crowd::dot(p,view_.speed)<=0) return;
    } else if (d>5) return;
    const bool walks=m.doing==Walk || m.doing==Hurry || m.doing==Run;
    const bool fixed=(m.doing==Queue && view_.still()) || m.act==city::ActCounter || (m.halt && m.look==minds::LookLara)
                     || (will_.firm && will_.firm(m.id));
    if (fixed) return;
    const float radius=m.outer ? 2.36f : view_.still() ? 1.29f : 1.49f;
    V2 step{(m.x-m.ox)/M,(m.z-m.oz)/M};
    V2 room=view_.room(p,radius);
    if (view_.still() || run) m.inland={};
    // A walker beside the kerb needs the whole crossing time to get
    // to the inland side. Look a full step ahead before choosing.
    if (!view_.still() && !run && !(net_->lies(m.ox,m.oz)&8)) {
        const V2 f=passing::unit(view_.speed), r=crowd::right_of(f);
        const float along=crowd::dot(p,f), off=crowd::dot(p,r);
        const V2 check=passing::limit(room,.76f)*M;
        if (along<0 || fabsf(crowd::dot(m.inland,f))>.45f) m.inland={};
        if (along>fabsf(off)+1.15f && crowd::dot(m.inland,m.inland)==0 &&
            (net_->lies(m.ox+check.x,m.oz+check.z)&24)) {
            const V2 other=r*(-copysignf(1.38f,off)-off);
            const V2 test=passing::limit(other,.76f)*M;
            if (!(net_->lies(m.ox+test.x,m.oz+test.z)&24)) {
                m.inland=passing::unit(other);
                m.bend.side=m.inland; m.bend.left=1.1f;
            }
        }
    }
    if (crowd::dot(m.inland,m.inland)>0) {
        room=m.inland*(std::max)(0.f,radius-crowd::dot(p,m.inland));
        m.course.hold=0;
    }
    if (run && crowd::size(room)<.02f) return;
    const float need=crowd::size(room);
    const bool still=view_.still();
    if (!walks && still && m.by.step==0xFF && need>.055f && !(m.extra&Child)) {
        V2 move=passing::limit(room,.64f);
        const V2 r=crowd::right_of(crowd::ahead_of(m.yaw));
        if (can_stand(me,m.ox+move.x*M,m.oz+move.z*M,w)) {
            take_step(m,uint8_t(crowd::dot(move,r)>0 ? city::ActAsideRight : city::ActAsideLeft),move.x*M,move.z*M);
            m.by.eyes=.8f;
        }
    }
    if (m.by.step!=0xFF) {
        if (still || need<.02f || (m.by.step!=city::ActAsideRight && m.by.step!=city::ActAsideLeft)) return;
        m.by.step=0xFF;
    }
    if (need>.01f && (!still || !walks)) {
        // She can overtake a walker or approach someone waiting at a window.
        const V2 dir=room*(1/need);
        const float time=(std::max)(.1f,(d-radius)/(crowd::size(view_.speed)+1.3f));
        float pace=(std::min)(need,dt*(still ? .82f : (std::min)(run ? 1.85f : 1.62f,need/time)));
        step=step+dir*(std::max)(0.f,pace-crowd::dot(step,dir));
        m.by.rest=1.3f;
    }
    // Do not let a second shoulder or a pull back to the centre of the
    // path spend the clearance that the earlier steering just bought.
    V2 away=d>.001f ? p*(1/d) : crowd::right_of(view_.front);
    float gap=(m.outer ? 2.16f : 1.22f)-d;
    if (!run && !still && need>.01f && d<radius+.5f) {
        // Keep a retreat open even if she starts walking during a turn.
        m.course.hold=0;
        gap=(std::max)(gap,(m.outer ? 2.24f : 1.24f)-d);
    }
    if (crowd::dot(m.inland,m.inland)>0) gap=(m.outer ? 2.12f : 1.31f)-d;
    if (!run && gap>-.4f) {
        const float speed=still ? 1.15f : 1.9f;
        float out=crowd::hold(gap,-10.f,speed*dt);
        step=step+away*(std::max)(0.f,out-crowd::dot(step,away));
    }
    if (still && view_.lens(p+step,.60f)) {
        const V2 r=crowd::right_of(view_.front);
        float off=crowd::dot(p,r),sign=off>=0 ? 1.f : -1.f;
        step=step+r*(sign*(std::max)(0.f,(std::min)(.62f-fabsf(off),1.18f*dt)-sign*crowd::dot(step,r)));
    }
    step=passing::limit(step,m.gait()*dt/M);
    if (crowd::dot(step,step)<.0000055f && !walks) step={};
    float x=m.ox+step.x*M,z=m.oz+step.z*M;
    if (fabsf(x-m.x)+fabsf(z-m.z)<.1f) return;
    // At the edge of the pavement, check both ways before using a
    // little of the road. A vehicle anywhere on the swept line wins.
    bool down=false;
    if (!still && !run && need>.01f && !(m.extra&Child) && !(net_->lies(m.ox,m.oz)&8) &&
        (net_->lies(x,z)&24)==8) {
        m.kerb_check=(std::min)(.5f,m.kerb_check+2*dt);
        if (m.kerb_check>=.4f) {
            down=true;
            const V2 target=passing::limit(room,.55f)*M;
            for (const auto& b:vehs_) {
                if (fabsf(out_[me].now.y-b.y)>700) continue;
                V2 rel{m.ox+target.x-b.x,m.oz+target.z-b.z}, speed{b.vx,b.vz};
                const float time=crowd::hold(crowd::dot(rel,speed)/(1+crowd::dot(speed,speed)),0.f,2.5f);
                rel=rel-speed*time;
                const float along=rel.x*b.sn+rel.z*b.cs;
                if (along>-b.rear-.9f*M && along<b.front+.9f*M && fabsf(rel.x*b.cs-rel.z*b.sn)<b.half+.9f*M) {
                    down=false;
                    break;
                }
            }
        }
    }
    const auto clear=[&](float tx,float tz) {
        const float y=out_[me].now.y;
        if (!can_stand(me,tx,tz,w) && !(down && (net_->lies(tx,tz)&24)==8 &&
            (!w.solid || !w.solid(m.ox,m.oz,tx,tz)))) return false;
        // A car may already have reached his margin. Never pin him
        // inside that margin or undo the traffic solver's escape step.
        if (!clear_of_vehs(tx,y,tz,.21f*M,&m)) return false;
        float nx,nz;
        return w.obstacle ? !w.obstacle(m.ox,y+400,m.oz,tx-m.ox,0,tz-m.oz,nx,nz)
                          : !w.free || w.free(tx,y,tz);
    };
    if (!clear(x,z)) {
        // At a kerb, shorten the turn or follow the kerb instead.
        // The easiest exit may be straight along her line of approach.
        for (float side : {0.f,.6f,-.6f,1.f,-1.f}) {
            const V2 turn=side==0 ? away*(std::min)(1.72f*dt,crowd::size(step)) :
                          step*(1-fabsf(side))+crowd::right_of(step)*side;
            const float tx=m.ox+turn.x*M, tz=m.oz+turn.z*M;
            if (crowd::dot(turn,away)<0 || !clear(tx,tz)) continue;
            m.x=tx; m.z=tz;
            if (walks) { m.vx=turn.x*M/dt; m.vz=turn.z*M/dt; }
            return;
        }
        // The pavement raster has square corners. When a diagonal
        // cuts across one, follow its clear edge until past the corner.
        if (!still && !run && need>.01f && d<1.7f) {
            V2 edge;
            float best=0;
            for (V2 axis : {V2{1,0}, V2{-1,0}, V2{0,1}, V2{0,-1}}) {
                const float gain=crowd::dot(axis,away+passing::unit(view_.speed)*.35f);
                if (gain<=best || !clear(m.ox+axis.x*.17f*M,m.oz+axis.z*.17f*M)) continue;
                edge=axis;
                best=gain;
            }
            if (best>0) {
                const float pace=1.54f*M;
                m.x=m.ox+edge.x*pace*dt; m.z=m.oz+edge.z*pace*dt;
                if (walks) { m.vx=edge.x*pace; m.vz=edge.z*pace; }
                return;
            }
        }
        if ((gap>-.05f || need>0) && clear_of_vehs(m.ox,out_[me].now.y,m.oz,.21f*M)) {
            m.x=m.ox; m.z=m.oz; m.vx=m.vz=0;
        }
        return;
    }
    m.x=x; m.z=z;
    if (walks) { m.vx=step.x*M/dt; m.vz=step.z*M/dt; }
}
