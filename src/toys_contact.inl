namespace {
void leave(Tick& t,P v) {
    t.v=v; t.launch=t.air=t.driven=true;
    if (dist(v)>1) t.face=unit(flat(v));
    her.ignore=t.row; her.cooldown=12; her.buffer=0;
    her.id=her.under=-1;
}
void slide(int i,Tick& t) {
    const auto& machine=toy(i);
    const float* v=machine.v;
    const bool wet=t.wet && (machine.flags&WET);
    P axis=unit(point(machine,her.leg+1)-point(machine,her.leg));
    const float sledSpeed=her.speed; // JOY winter
    float accel=(-axis.y-v[0]*(wet?.54f:1))*4.73f;
    her.speed=clip(her.speed+accel+clip((55-her.speed)*.09f,0,2.8f),32,fmaxf(34,v[1]*rate*(wet?1.12f:1)));
    const bool sled=(machine.flags&winter::sled)!=0; // JOY winter
    if (sled) her.speed=clip(sledSpeed+4.73f*(-axis.y-v[0]),42,v[1]*rate);
    her.along+=her.speed;
    bool end=false;
    for (;;) {
        const float len=length(point(machine,her.leg+1)-point(machine,her.leg));
        if (her.along<len) break;
        if (her.leg+2>=machine.count) { her.along=len; end=true; break; }
        her.along-=len; ++her.leg;
    }
    const P a=point(machine,her.leg),b=point(machine,her.leg+1);
    axis=unit(b-a);
    const float f=her.along/fmaxf(1,length(b-a));
    const float width=(1-f)*pt(machine,her.leg).w+f*pt(machine,her.leg+1).w;
    P run=unit(flat(axis));
    if (her.leg+2<machine.count) {
        const P next=unit(flat(point(machine,her.leg+2)-b));
        run=unit(mix(run,next,.5f*smooth(1-length(b-a)*(1-f)/500)));
    }
    if (her.leg) {
        const P prior=unit(flat(a-point(machine,her.leg-1)));
        run=unit(mix(run,prior,.5f*smooth(1-her.along/500)));
    }
    const float turn=dot(right(her.axis),run);
    her.lean+=.24f*(clip(2*turn+.24f*t.side,-.42f,.42f)-her.lean);
    if (sled) { // JOY winter. Hold a line with the stick centred.
        her.omega=.78f*her.omega+.064f*t.side;
        const float room=fmaxf(0,width-132);
        her.offset=clip(her.offset+her.speed*her.omega,-room,room);
    } else her.offset+=.18f*(t.side*fmaxf(0,width-110)-her.offset);
    her.axis=run;
    const auto bank=[&](uint32_t j) {
        if (!j || j+1>=machine.count) return 0.f;
        const P in=unit(flat(point(machine,j)-point(machine,j-1)));
        const P out=unit(flat(point(machine,j+1)-point(machine,j)));
        return -.24f*dot(right(in),out);
    };
    const float roll=bank(her.leg)*(1-f)+bank(her.leg+1)*f;
    t.p=mix(a,b,f)+right(run)*her.offset+up(roll*her.offset);
    t.face=run; t.v=axis*her.speed;
    t.driven=true;
    if (sled) { // JOY winter
        State& parked=states[i];
        parked.at=t.p; parked.angle=atan2f(run.x,run.z);
        parked.extra=atan2f(-axis.y,dist(axis));
        if (end || t.jump) parked.gone=true;
        if (end && !t.jump) {
            t.v={}; t.air=false; her.id=her.under=-1; her.cooldown=14; her.ignore=i;
            return;
        }
    }
    if (her.age%31==15) cue(i,t.p,1);
    if (t.jump || end || (v[4] && !(machine.flags&COVERED) && fabsf(t.side)>.9f && her.age>7 && dot(t.stick,run)<.3f)) {
        const P out=run*fmaxf(her.speed,end?v[2]*rate:0)+right(run)*(t.side*38);
        leave(t,out+up(t.jump?78.f:14.f));
    }
}
void swing(int i,Tick& t) {
    auto& s=states[i];
    const auto& machine=toy(i);
    const float* v=machine.v;
    const P anchor=pivot(machine);
    const float r=fmaxf(100,length(point(machine,1)-point(machine)));
    const float reach=v[2]==2?0.f:865.f;
    const float before=s.omega;
    const float limit=clip(v[1],12,110)*rad;
    const float pump=dot(t.stick,s.axis);
    const float l=r+reach*.46f;
    s.omega+=(-4.73f*sinf(s.angle)+pump*v[0]*(pump*s.omega>=0?2.9f:.65f))/l;
    s.omega=clip(s.omega,-145/l,145/l);
    s.angle+=s.omega;
    const bool apex=fabsf(s.angle)>=limit || (s.omega*before<=0 && her.age>3);
    s.angle=clip(s.angle,-limit,limit);
    if (apex) s.omega=-before*.56f;
    const P hand=grip(machine,s);
    t.face=s.axis; t.p=hand-up(reach);
    const P moving=is(int(v[3]),LIFT)?states[int(v[3])].delta:P{};
    t.v=(s.axis*cosf(s.angle)+up(sinf(s.angle)))*(l*before)+moving;
    t.driven=true;
    if (t.jump || (apex && s.angle>0 && !t.action && v[2]!=2)) {
        const float side=before<0?-1.f:1.f;
        const P out=s.axis*(side*fmaxf(50,fabsf(l*before*cosf(s.angle))))+moving;
        leave(t,out+up(fmaxf(58,t.v.y-moving.y+39))+right(t.face)*(28*t.side));
        cue(i,anchor,2);
    }
}
void driven(int i,Tick& t) {
    auto& s=states[i];
    const Toy& m=toy(i);
    t.row=i; ++her.age;
    if (m.kind==LIFT) {
        const P ahead=dir(s.angle);
        her.departed|=!s.station;
        t.p=s.at; t.v=s.delta; t.face=ahead; t.driven=true;
        if (t.jump || (s.station && her.departed)) {
            const P out=s.delta+ahead*(t.jump?42.f:48.f);
            leave(t,out+up(t.jump?75.f:16.f));
            her.cooldown=22;
        }
    }
    if (m.kind==CHUTE) slide(i,t);
    if (m.kind==SWING) swing(i,t);
    if (m.kind==SPRING) {
        her.high|=t.jump;
        s.press=M*m.v[2]*sinf(pi*her.age/4);
        t.p=her.p-up(s.press); t.face=her.axis; t.driven=true;
        if (her.age>=4) {
            const P way=dist(t.stick)>.2f?unit(flat(t.stick)):her.axis;
            const float speed=fmaxf(her.speed,m.v[3]*rate);
            leave(t,way*speed+up(throw_speed(m.v[her.high?1:0])));
            s.press=0; cue(i,t.p,2);
        }
    }
}
bool wind(int i,Tick& t) {
    const Toy& m=toy(i);
    const P a=point(m), b=point(m,1);
    const float y=fminf(a.y,b.y),top=y+m.v[1]*M;
    if (fabsf(t.p.x*2-a.x-b.x)>fabsf(a.x-b.x) || fabsf(t.p.z*2-a.z-b.z)>fabsf(a.z-b.z) ||
        t.p.y<y-90 || t.p.y>fmaxf(top,fmaxf(a.y,b.y))+100) return false;
    const float pulse=m.v[2]>0?1+.14f*sinf(float(fmod(now,m.v[2]))*(2*pi/m.v[2])):1;
    const float accel=m.v[0]*M/900*pulse;
    const float want=clip((top-t.p.y)*.14f,-32,102);
    // Cancel the native gravity only inside this updraft. Bleed speed near the lip.
    const float prior=her.last==i?her.velocity.y:(t.air?t.v.y:0);
    float speed=prior+clip(want-prior,-6,accel);
    // The native step has already moved her if airborne. A hard landing
    // spends its downward velocity on the grate, never underneath it.
    const float base=t.air?t.p.y-t.v.y:t.p.y;
    if (base+speed<y || (speed<0 && t.p.y<y+64)) speed=fminf(14,accel);
    t.p.y=fmaxf(y,base+speed);
    t.row=i;
    leave(t,flat(t.v)+up(speed+(t.jump?55:0)));
    her.cooldown=t.jump?14:0;
    return true;
}
}
// JOY rope. A cabin that comes at her faster than its glass is thick: it knocks her out of its way. An open door does not.
bool struck(Tick& t) {
    const auto& line=rope::line();
    for (int i:active) {
        const Toy& m=toy(i);
        if (!cable(m) || m.v[7]<3 || (her.cab>=0 && toy(her.cab).v[8]==m.v[8])) continue;
        const State& s=states[i];
        const P is_=t.p-s.at, was=her.p-(s.at-s.delta);
        const float reach=line.wide*M+105, up_=(line.floor-line.roof)*M;
        if (dist(is_)>=reach || dist(was)<reach-12 || dist(was)>reach+400 || is_.y<-700 || is_.y>up_-90) continue;
        const P out=unit(flat(was));
        const float side=dot(out,right(dir(s.angle)));
        const auto& c=line.cabin[size_t(m.v[8])];
        if (is_.y>-120 && fabsf(side)>.86f && c.door[side>0?rope::Right:rope::Left]>.45f) continue;
        const float hit=dot(flat(s.delta)-flat(t.v),out);
        t.p=t.p+flat(s.at-t.p)+out*(reach+4);
        t.row=i;
        if (t.air || hit>22) leave(t,flat(s.delta)+out*fmaxf(12,.35f*hit)+up(t.air?fminf(18,t.v.y+10):26));
        her.cab=-1; her.drift={};
        return true;
    }
    return false;
}
void step(Tick& t) {
    t.row=-1; t.driven=t.launch=false;
    const float fallen=fmaxf(0,-t.v.y); // JOY rope
    if (!t.free || (busy() && length(t.p-her.p)>1100)) { her={}; rope::line().aboard=-1; return; }
    if (her.cooldown) --her.cooldown;
    if (her.buffer) --her.buffer;
    if (t.jump) her.buffer=5;
    if (!busy() && struck(t)) { // JOY rope
    } else if (busy()) {
        // JOY winter. On an older chute the parked runner may be a little below the lip.
        if (is(her.id,CHUTE) && !(toy(her.id).flags&winter::sled) && !t.jump && her.speed>=30) {
            for (int i:active) {
                const auto& m=toy(i);
                if (!(m.flags&winter::sled) || states[i].gone || length(t.p-point(m))>196) continue;
                const P axis=unit(flat(point(m,1)-point(m)));
                if (dot(axis,her.axis)<.65f) continue;
                her.id=i; her.leg=her.age=0; her.axis=axis;
                her.omega=her.offset=her.lean=her.along=0;
                her.speed=fmaxf(her.speed,66);
                break;
            }
        }
        driven(her.id,t);
    } else {
        int id=-1;
        Deck best;
        float gap=1e9f;
        for (int i:active) {
            const Toy& m=toy(i);
            auto& s=states[i];
            if (!s.open || (her.ignore==i && her.cooldown) || dist(t.p-s.centre)>s.radius+1200) continue;
            const P a=point(m),b=point(m,1);
            if (m.kind==BELT && (m.flags&(winter::fair|winter::snow))) continue; // JOY winter. Static surfaces.
            if (m.kind==WIND && wind(i,t)) break;
            if (m.kind==SWITCH && !t.air && dist(t.p-b)<275 && fabsf(t.p.y-b.y)<170 &&
                dot(unit(flat(a-b)),t.face)>.32f && t.action && now-s.event>.68 && !(s.called && m.v[1])) {
                s.event=now; trigger(i,now);
                t.row=i; cue(i,a,0);
                break;
            }
            if (m.kind==SWING) {
                // JOY mend2. The loose foot of a travelling hook swings out
                // to meet a jump. Keep the catch local to the visible iron.
                const bool boarding=m.v[2]==2 && t.air && is(int(m.v[3]),LIFT);
                if (boarding) {
                    const P rest=pivot(m)+(b-a), towards=flat(t.p-rest);
                    const float reach=dist(towards), radius=length(b-a);
                    if (reach<1.35f*M && fabsf(rest.y-t.p.y)<M && radius>2*M) {
                        const P swingTo=unit(towards)*fminf(reach,.94f*M);
                        const P was=flat(grip(m,s)-rest), change=swingTo-was;
                        const P offset=was+unit(change)*fminf(58,dist(change));
                        if (dist(offset)>1) {
                            s.axis=unit(offset);
                            s.angle=asinf(clip(dist(offset)/radius,0,.8f));
                            s.omega=0;
                        }
                    }
                }
                const P delta=grip(m,s)-t.p-up(m.v[2]==2?0.f:865.f);
                if (dist(delta)<210 && fabsf(delta.y)<175) {
                    her.id=i; her.age=0;
                    const P approach=dist(t.v)>8?unit(flat(t.v)):t.face;
                    if (fabsf(s.angle)<(boarding?.01f:.08f)) s.axis=approach; // JOY mend2
                    else if (dot(s.axis,approach)<0) { s.axis=s.axis*(-1); s.angle=-s.angle; }
                    her.axis=s.axis;
                    s.omega=fmaxf(55,dist(t.v))/fmaxf(360,length(b-a)+360);
                    if (boarding) t.jump=false; // JOY mend2. The boarding press is spent.
                    cue(i,t.p,0); driven(i,t);
                    break;
                }
            }
            Deck d;
            if (!surface(i,rides(i,t.p),d,52) && !(m.kind==LIFT && her.under==i && surface(i,t.p-s.delta,d,52))) continue;
            // JOY keep. Only a downhill approach starts a fresh slide on the washer's water.
            if (m.kind==CHUTE && !strcmp(m.name,"night_runoff") &&
                dot(dist(t.stick)>.1f?t.stick:t.face,flat(d.axis))<-.15f) continue;
            if (m.flags&winter::sled) { // JOY winter
                if (s.gone || dist(t.p-a)>355 || dist(t.v)<30 || dot(t.face,d.axis)<.12f) continue;
            }
            const P shift=travel(i,t.p,d);
            const float dy=t.p.y-d.p.y;
            // A rail or a roof's verge has a stouter body than the line she slides on. She came down on it: that counts.
            // JOY mend2. Jump can already have taken her a step above the
            // cloth by this call. Check where the push started as well.
            if (m.kind==SPRING && t.jump && t.air && t.v.y>0 && dy>=0 && dy<150) {
                Deck sole;
                const P from=t.p-t.v;
                if (surface(i,from,sole) && fabsf(from.y-sole.p.y)<55) {
                    id=i; best=d; gap=0;
                    break;
                }
            }
            const bool dropped=t.air && t.v.y<=0 && her.under!=i && (m.kind==CHUTE || m.kind==SPRING || m.kind==SOFT);
            if (dy>fmaxf(her.under==i?130.f:dropped?96.f:46.f,-shift.y+25) || dy< -fmaxf(118,shift.y+40) ||
                (t.air && t.v.y>0 && her.under!=i)) continue;
            if (fabsf(dy)<gap || (m.flags&winter::sled)) { // JOY winter
                id=i; best=d; gap=fabsf(dy);
                if (m.flags&winter::sled) break;
            }
        }
        // JOY rope. A jump in a cabin or on its roof is an ordinary jump, in a room that moves: see below.
        if (id>=0 && cable(toy(id)) && (t.jump || (t.air && t.v.y>0))) { her.cab=id; id=-1; }
        if (t.row<0 && id>=0) {
            const Toy& m=toy(id);
            const float* v=m.v;
            State& s=states[id];
            const P a=point(m),b=point(m,1);
            const bool first=her.last!=id;
            t.row=id;
            const P delta=travel(id,t.p,best);
            if (first) {
                cue(id,t.p,0);
                if (m.link>=0 && m.kind!=WAY) trigger(m.link,now);
            }
            if (m.kind==SPRING && (first || t.jump) && (t.air || t.v.y<0 || t.jump) && (now-s.event>2 || her.buffer)) {
                s.event=now;
                her.id=id; her.age=0; her.high=her.buffer>0;
                her.p=t.p; her.p.y=best.p.y;
                her.axis=t.face; her.speed=dist(t.v);
                driven(id,t);
            } else if (m.kind==LIFT && (m.flags&SEAT)) {
                her.id=id; her.age=0; her.departed=false; her.axis=dir(s.angle);
                driven(id,t);
            } else if (m.kind==CHUTE && (t.air || dot(t.face,flat(best.axis))>-.3f || best.f<.15f)) {
                her.id=id; her.age=0; her.axis=unit(flat(best.axis)); her.leg=best.leg;
                her.speed=fmaxf(43,dist(t.v)); her.lean=0;
                if (m.flags&winter::sled) { her.speed=fmaxf(66,her.speed); her.omega=0; } // JOY winter
                her.offset=clip(best.side,-best.half*.7f,best.half*.7f);
                her.along=best.f*length(point(m,best.leg+1)-point(m,best.leg));
                driven(id,t);
            } else if (t.jump || (t.air && t.v.y>0)) {
                P out=flat(t.v)+delta+up(fmaxf(75,t.v.y));
                if (m.kind==SPIN) out=out+unit(dist(delta)>2?delta:t.face)*(v[2]*rate);
                leave(t,out);
            } else {
                t.p=t.p+flat(delta);
                t.p.y=best.p.y+(m.kind==BELT?delta.y:0);
                t.v=flat(t.v)+delta; t.air=false;
                if (cable(m)) { // JOY rope. Her weight, and what she brings along when she lands.
                    const P off=flat(t.p-s.at), hit=flat(t.v)-flat(delta);
                    rope::V knock{};
                    if (first) knock=metre(hit*30)+metre(off)*(.9f*fminf(14,float(fallen)/M*30));
                    rope::line().weigh(int(v[8]),metre(off),knock);
                }
                if (m.kind==BELT) {
                    const float span=length(point(m,best.leg+1)-point(m,best.leg));
                    const bool edge=v[0]<0 ? !best.leg && best.f*span<length(delta)+10 :
                        best.leg+2==m.count && (1-best.f)*span<length(delta)+10;
                    if (edge && dot(t.v,delta)>0) leave(t,t.v+up(12));
                }
                if (m.kind==SPIN) s.extra=clip(s.extra+dot(flat(t.v)-delta,unit(right(t.p-a)))*.00003f/fmaxf(.1f,v[1]),-.08f,.08f);
                if (m.kind==SOFT) {
                    if (first) s.event=now;
                    const float age=float(now-s.event);
                    s.press=v[0]*M*smooth(age*10)*(1-smooth((age-.1f)*2.5f));
                    t.p.y=fmaxf(a.y,b.y)-s.press;
                }
                if (m.kind==BREAK && first && (s.event< -1e8 || now-s.event>v[0]+v[1])) s.event=now;
                if (m.kind==TILT) {
                    s.extra=clip((.5f-best.f)*4,-1,1)*fminf(.31f,1.65f*v[1]*M/fmaxf(1,dist(b-a)));
                    if (v[2]>0 && best.f<.48f) {
                        // JOY mend2. A runner goes across the potato plank
                        // in eight ticks. Let the sack fall on the first one.
                        const bool across=!strcmp(m.name,"old_spuds") && dist(t.stick)>.2f;
                        if (first && now-s.event>2) s.event=now-(across?.45:0);
                        if (now-s.event>=.63 && now-s.event<.70) {
                            s.omega=-.19f; s.event=now-.72;
                            cue(id,b,2);
                            const P out=across?unit(flat(t.stick))*47:flat(t.v)+unit(flat(a-b))*42; // JOY mend2
                            leave(t,out+up(throw_speed(v[3])));
                        }
                    }
                }
            }
        }
    }
    bool within=false; // JOY rope
    if (t.row>=0) { her.cab=cable(toy(t.row))?t.row:-1; within=her.cab>=0; her.drift=within?states[t.row].delta:P{}; }
    her.last=t.row; her.under=(!t.air && !t.driven)?t.row:-1;
    if (t.row<0 && her.cab>=0) {
        // In the air she goes on as the cabin went when her feet left it. Close to it that is where it goes itself.
        const Toy& m=toy(her.cab);
        const State& s=states[her.cab];
        const bool roof=m.v[7]<3;
        const P at=t.p-(s.at-s.delta);
        within=dist(at)<m.v[1]*M+(roof?130:15) && at.y>-60 && at.y<(roof?3.f:1.95f)*M;
        if (!t.air && !within) { her.cab=-1; her.drift={}; }
        else {
            her.drift=within?s.delta:P{her.drift.x*.995f,her.drift.y*.9f,her.drift.z*.995f};
            t.p=t.p+her.drift;
            t.row=her.cab;
        }
    }
    { // JOY rope
        auto& line=rope::line();
        line.aboard=within?int(toy(her.cab).v[8]):-1;
        line.on_roof=within && toy(her.cab).v[7]<3;
    }
    if (!is(her.id,SPRING)) her.p=t.p;
    her.velocity=t.v;
}
