namespace {
constexpr float X=city::kX*1024.f,Z=city::kZ*1024.f,Y=2560,angleScale=65536/(2*pi);
template<class V> V& field(uint8_t* item,unsigned off) { return *reinterpret_cast<V*>(item+off); }
P position(uint8_t* it) {
    return {field<int>(it,tr1::ITEM_POS_X)-X,Y-field<int>(it,tr1::ITEM_POS_Y),field<int>(it,tr1::ITEM_POS_Z)-Z};
}
void level(float* dest,P p) { dest[0]=X+p.x; dest[1]=Y-p.y; dest[2]=Z+p.z; }
bool air(uint8_t* it) { return (field<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)!=0; }
struct Saved { char name[20]; };
std::vector<Saved> keptRows;
std::wstring path;
bool readKept=false, pendingRead=false;
int retry=0;
void restore() {
    path.clear(); readKept=false; keptRows.clear(); retry=0;
    pendingRead=book.count!=0;
}
void readWays() {
    pendingRead=false;
    keptRows.reserve(book.count);
    wchar_t root[MAX_PATH];
    const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if (!n || n>=MAX_PATH-40) return;
    path=std::wstring(root)+L"\\TRR\\Kingsmere-ways.bin";
    std::vector<uint8_t> data;
    auto looks=[](const std::vector<uint8_t>& bytes) {
        if (bytes.size()<8 || memcmp(bytes.data(),"WAYS0001",8)) return kept::Later;
        return (bytes.size()-8)%20?kept::Broken:kept::Whole;
    };
    const auto found=kept::read(path,data,1<<20,looks);
    readKept=found!=kept::NotOurs;
    if (found!=kept::Good) return;
    for (size_t j=8;j<data.size();j+=20) {
        Saved row;
        memcpy(row.name,data.data()+j,20);
        if (!row.name[19]) {
            keptRows.push_back(row);
            for (int i=0;i<int(book.count);++i) if (!strcmp(row.name,toy(i).name)) {
                trigger(i,-1,true);
                break;
            }
        }
    }
    keptRows.reserve(keptRows.size()+book.count);
    dirty=false;
}
void remember() {
    if (!dirty || !readKept || --retry>0) return;
    for (int i=0;i<int(book.count);++i) {
        const Toy& m=toy(i);
        if (!(m.flags&KEPT || m.kind==WAY) || !states[i].called) continue;
        if (std::none_of(keptRows.begin(),keptRows.end(),[&](const Saved& a){ return !strcmp(a.name,m.name); })) {
            Saved row;
            memcpy(row.name,m.name,20); keptRows.push_back(row);
        }
    }
    dirty=!kept::write(path,"WAYS0001",8,keptRows.data(),keptRows.size()*20);
    retry=dirty?150:0;
}
struct Turn {
    P v;
    float w;
    Turn(P axis,float a):v(axis*sinf(a*.5f)),w(cosf(a*.5f)) {}
    P apply(P p) const { return p+cross(v,p*w+cross(v,p))*2; }
};
float lever(const State& s,const Toy& m) {
    const float dt=float(now-s.event);
    return 1.12f*smooth((dt-.07f)*4)*(m.v[1] && s.called?1:1-smooth((dt-.39f)*4));
}
float taken=0; // how far a lift has just raised her
// This step's and the last one's, with a number each: the picture runs evenly from one to the other as she does. A mark on a
// running belt has none, it is a different one every time.
struct Shown { city::Moving m; int id; };
std::vector<Shown> picture, earlier;
std::mutex gate;
void publish() {
    rope::publish(); // JOY rope
    const std::lock_guard<std::mutex> lock(gate);
    picture.swap(earlier);
    picture.clear();
    if (active.empty()) return;
    const auto* file=city::file();
    if (!file) return;
    size_t count=0;
    const auto* props=file->get<city::Thing>("THNG",count);
    if (!props) return;
    for (int i:active) {
        const Toy& m=toy(i);
        const State& s=states[i];
        const P a=point(m),b=point(m,1);
        for (int j=0;j<m.props && unsigned(m.prop+j)<count;++j) {
            const auto& r=props[m.prop+j];
            const int role=(r.seed>>16)==0x6a79?int(r.seed&65535):0;
            P pivotAt=a,shift={},axis=up(1);
            float angle=0;
            uint32_t seed=r.seed;
            if (role==0) switch (m.kind) {
            case LIFT: shift=s.at-a; if (m.v[2]==999) angle=s.angle; break;
            case SPIN: angle=s.angle; break;
            case SWING:
                shift=pivot(m)-a; axis=right(s.axis); angle=-s.angle;
                break;
            case TILT: pivotAt=(a+b)*.5f; axis=right(unit(flat(b-a))); angle=-s.angle; break;
            case SWITCH: pivotAt=a-up(.36f*M); axis=right(unit(flat(b-a))); angle=lever(s,m); break;
            case SPRING:
                if ((r.seed>>16)==0x6a79) seed=unsigned(clip(s.press,0,65535));
                else shift.y=-s.press;
                break;
            case BREAK:
                if (s.gone) continue;
                shift.y=-s.press;
                break;
            case WAY:
                if (m.v[0]==-2) { if (s.called) continue; }
                else {
                    if (!s.called) continue;
                    if (m.v[0]!=-3) {
                        axis=right(unit(flat(b-a))); angle=-1.37f*(1-smooth(float((now-s.start)/openTime)));
                    }
                }
                break;
            case WIND: case CHUTE: case BELT: case SOFT: break;
            }
            if (role==1 && m.kind==CHUTE) {
                if (her.id!=i) continue;
                const float f=float(fmod(now*3.7,1.));
                shift=her.p-a-her.axis*(242*f)+up(8+94*f*(1-f));
                angle=atan2f(-her.axis.x,-her.axis.z);
            }
            if (role==1 && m.kind==BELT) {
                const float stride=.39f*M;
                float mark=float(fmod(fabs(now-s.start)*fabsf(m.v[0])*M,stride));
                if (!s.open) mark=0;
                for (uint32_t k=0;k+1<m.count;++k) {
                    const P u=point(m,k),d=point(m,k+1)-u;
                    const float len=length(d),turn=atan2f(d.x,d.z)*.5f;
                    for (;mark<len;mark+=stride) {
                        const P at=m.v[0]<0?u+d*(1-mark/len):u+d*(mark/len);
                        picture.push_back({{{at.x,at.y,at.z},{0,sinf(turn),0,cosf(turn)},r.mesh-file->first_prop,
                            r.tint,r.seed,unsigned(r.flags),pt(m,k).w/fmaxf(1,pt(m).w)},-1});
                    }
                    mark-=len;
                }
                continue;
            }
            if (role==2 && m.kind==TILT) {
                const float t=float(now-s.event);
                shift.y=-M*1.1f*smooth((t-.41f)*4.55f)*(1-smooth((t-1.12f)*1.28f));
            }
            if (role==2 && m.kind==WIND) seed=s.open?unsigned(fmod(now,1.)*65535):0;
            if (role==1 && m.kind==WIND) {
                if (!s.open) continue;
                const float f=float(fmod(now*.67,1.));
                shift=up(f*M*fmaxf(.5f,m.v[1]-1));
                shift.x=67*sinf(f*2*pi); shift.z=45*sinf(f*3*pi);
            }
            if (role==3 && (m.flags&winter::sled)) { // JOY winter
                shift=s.at-a; angle=s.angle;
            }
            Turn q(axis,angle),yaw(up(1),-r.yaw/angleScale);
            if (role==3 && (m.flags&winter::sled)) yaw=Turn({1,0,0},s.extra); // JOY winter
            const P pos=pivotAt+shift+q.apply(vec(r.p)-pivotAt);
            const P u=q.v*yaw.w+yaw.v*q.w+cross(q.v,yaw.v);
            picture.push_back({{{pos.x,pos.y,pos.z},{u.x,u.y,u.z,q.w*yaw.w-dot(q.v,yaw.v)},
                r.mesh-file->first_prop,r.tint,seed,unsigned(r.flags)|(m.kind==SPRING?0x8000u:0u),r.scale/4096.f},m.prop+j});
        }
    }
}
P prior;
bool falling=false, jumpWas=false, actionWas=false, allowed=false, hand=false;
float fall=0;
int flying=0;
int gettingUp=0; // JOY winter
int slidOut=0; bool slid=false; // JOY pause: off the end of a chute and up into a run
moves::Move flight=moves::None;
void pose(const Tick& t) {
    moves::Want w;
    w.yaw=atan2f(t.face.x,t.face.z);
    float hips=392;
    if (t.row>=0) {
        const Toy& m=toy(t.row);
        auto& s=states[t.row];
        if (t.launch && (m.kind==SWING || m.kind==TILT || m.kind==SPRING)) {
            // Let go at rest she only drops; out of a swing she flies on.
            const bool drops=m.kind==SWING && m.v[2]!=2 && dist(t.v)<20;
            flight=drops?moves::JibDrop:m.kind==SWING?moves::ToyRelease:moves::ToyThrow;
            flying=drops?21:m.kind==SWING?13:18;
        } else if (m.kind==LIFT && !t.launch && (m.flags&SEAT)) {
            w.move=moves::ToySeat; hips=202;
        } else if (m.kind==SWING) {
            w.move=m.v[2]==2?moves::ToyHook:moves::ToyBar;
            const P at=grip(m,s);
            w.grip=m.v[2]==1?moves::Pole:moves::Rung;
            w.phase=clip(.5f+.38f*s.angle); w.pitch=-.42f*s.angle;
            if (m.v[2]==2) {
                w.held=2; level(w.hand[1],at+up(621));
                if (her.age<20) { w.move=moves::HookOn; w.phase=.36f+.032f*her.age; w.pitch=0; }
            }
            else {
                w.held=3;
                const Turn arc(right(s.axis),-s.angle);
                for (int j=0;j<2;++j) level(w.hand[j],at+arc.apply({(2*j-1)*(m.v[2]==1?13.f:98.f),0,0}));
            }
        } else if (m.kind==CHUTE && !t.launch) {
            w.move=m.v[3]?moves::ToyRail:moves::ToySeat;
            hips=m.v[3]?345.f:87.f;
            if (m.flags&winter::sled) { // JOY winter
                const auto move=s.gone?moves::SledOff:her.age<21?moves::SledOn:moves::SledRide;
                if (moves::available(move)) w.move=move;
                if (s.gone) gettingUp=32;
                hips+=52;
                if (!s.gone && her.age<21) hips+=253*(1-smooth(her.age/20.f));
            }
            w.roll=her.lean; w.pitch=atan2f(-t.v.y,dist(t.v))*.56f;
            if (m.v[3]) w.yaw+=1.22f;
        } else if (m.kind==TILT) { w.move=moves::ToyTilt; w.pitch=-s.angle; }
        else if (m.kind==SOFT && now-s.event<.68) w.move=moves::ToySoft;
        else if (m.kind==SPRING) { w.move=moves::Land; hips=341; }
        else if (m.kind==WIND) w.move=moves::FlyUp;
    }
    if (hand) { palm::hold({},0); hand=false; }
    for (int i:active) if (is(i,SWITCH)) {
        const Toy& m=toy(i);
        const State& s=states[i];
        float dt=float(now-s.event);
        if (dt<0 || dt>.52f || length(point(m,1)-t.p)>340) continue;
        const P a=point(m),axis=right(unit(flat(point(m,1)-a)));
        const P h=a-up(.36f*M)+Turn(axis,lever(s,m)).apply(up(.36f*M));
        palm::hold({X+h.x,Y-h.y,Z+h.z},smooth(dt*10)*smooth((.52f-dt)*8));
        hand=true;
    }
    if (gettingUp && !t.driven) { // JOY winter. The first new step interrupts the dismount.
        if (t.air || dist(t.v)>4 || w.move!=moves::None) gettingUp=0;
        else {
            if (moves::available(moves::SledOff)) w.move=moves::SledOff;
            w.phase=1-gettingUp/33.f;
            hips=139+253*smooth(w.phase*1.8f);
            --gettingUp;
        }
    }
    const bool seated=t.row>=0 && toy(t.row).kind==CHUTE && !toy(t.row).v[3] && !(toy(t.row).flags&winter::sled); // JOY pause
    if (seated) slidOut=0;
    else if (slid && !t.driven && !t.air && moves::available(moves::SoftLand)) slidOut=22;
    slid=seated;
    if (slidOut) {
        if (t.air || t.driven || w.move!=moves::None) slidOut=0;
        else {
            // Up from the end of the chute as out of a low landing: knees together, straight into her stand.
            w.move=moves::SoftLand; w.phase=.22f+.78f*(1-slidOut/22.f);
            w.hips=moves::Rooted; hips=0;
            --slidOut;
        }
    }
    if (!t.air || w.move!=moves::None) flying=0;
    if (flying>0) { w.move=flight; --flying; }
    if (w.move!=moves::None) {
        level(w.body,t.p+up(hips)); moves::want(w);
    }
}
void set(uint8_t* it,const Tick& t) {
    field<int>(it,tr1::ITEM_POS_X)=int(lroundf(X+t.p.x));
    field<int>(it,tr1::ITEM_POS_Y)=int(lroundf(Y-t.p.y));
    field<int>(it,tr1::ITEM_POS_Z)=int(lroundf(Z+t.p.z));
    if (!t.driven) return;
    field<uint16_t>(tr1::lara_info(),tr1::INFO_FLAGS_3C)&=0x7fffu;
    auto& flags=field<uint16_t>(it,tr1::ITEM_FLAGS);
    flags=uint16_t((flags&~tr1::ITEM_AIRBORNE)|(t.launch?tr1::ITEM_AIRBORNE:0));
    field<int16_t>(it,tr1::ITEM_ROT_Y)=field<int16_t>(g_base,tr1::RVA_MOVE_ANGLE)=int16_t(lroundf(atan2f(t.face.x,t.face.z)*angleScale));
    const int16_t anim=t.launch?tr1::ANIM_FALL_FORWARD:tr1::ANIM_STOP;
    auto* rec=field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR)+anim*tr1::ANIM_STRIDE;
    field<int16_t>(it,tr1::ITEM_ANIM)=anim;
    field<int16_t>(it,tr1::ITEM_FRAME)=field<int16_t>(rec,tr1::ANIM_FIRST_FRAME);
    field<int16_t>(it,tr1::ITEM_STATE)=field<int16_t>(it,tr1::ITEM_GOAL)=field<int16_t>(rec,tr1::ANIM_STATE);
    field<int16_t>(it,tr1::ITEM_SPEED)=t.launch?int16_t(lroundf(dist(t.v))):0;
    field<int16_t>(it,tr1::ITEM_FALL_SPEED)=t.launch?int16_t(lroundf(-t.v.y)):0;
}
}
void draw(std::vector<city::Moving>& out,float,double,float,float) {
    const float share=clip(float(field<const int32_t>(g_base,tr1::RVA_FRAME_FRAC))/256.f);
    {
        const std::lock_guard<std::mutex> lock(gate);
        size_t j=0;                     // both lists are in the order of the rows
        for (const Shown& now_:picture) {
            out.push_back(now_.m);
            if (now_.id<0) continue;
            while (j<earlier.size() && earlier[j].id<now_.id) ++j;
            if (j>=earlier.size() || earlier[j].id!=now_.id) continue;
            const city::Moving& a=earlier[j].m;
            city::Moving& b=out.back();
            const P way=vec(b.p)-vec(a.p);
            if (dot(way,way)>350.f*350.f) continue;
            float same=0, all=0;
            for (int k=0;k<4;++k) same+=a.q[k]*b.q[k];
            for (int k=0;k<3;++k) b.p[k]=a.p[k]+(b.p[k]-a.p[k])*share;
            for (int k=0;k<4;++k) { b.q[k]=a.q[k]*(same<0?share-1:1-share)+b.q[k]*share; all+=b.q[k]*b.q[k]; }
            all=1/sqrtf(fmaxf(1e-6f,all));
            for (float& q:b.q) q*=all;
        }
    }
    rope::draw(out,share); // JOY rope
    beacon::draw(out,share); // JOY beacon
}
void before(uint8_t* it,bool free) {
    allowed=false;
    if (!book.count || !it) return;
    if (free && pendingRead) readWays();
    prior=position(it);
    winter::step(it); // JOY winter
    const int ticks=daylight::clock_ticks().load();
    static int lastTick=-100000;
    const double dt=(double(ticks)-lastTick)/30.;
    lastTick=ticks;
    {   // JOY rope
        const auto& air=weather::state();
        auto& line=rope::line();
        line.wind=air.wind.load(); line.from[0]=air.from_x.load(); line.from[1]=air.from_z.load(); line.hour=year::hour();
    }
    advance(prior,fabs(dt)>1?ticks/30.:now+1./30,year::hour(),year::today());
    const auto& link=hook::wall_link();
    allowed=free && field<int16_t>(it,tr1::ITEM_HITPOINTS)>0 && !field<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)
        && !(link.attached && link.attached());
    if (!allowed || (busy() && length(prior-her.p)>800)) {
        her={}; flying=0; gettingUp=0; // JOY winter
        rope::line().aboard=-1; // JOY rope
        if (hand) { palm::hold({},0); hand=false; }
        publish();
        return;
    }
    falling=air(it);
    auto& speed=field<int16_t>(it,tr1::ITEM_FALL_SPEED);
    fall=falling?float(speed):0;
    if (fall>60) {
        const P future=prior+dir(field<int16_t>(g_base,tr1::RVA_MOVE_ANGLE)/angleScale)*float(field<int16_t>(it,tr1::ITEM_SPEED));
        for (int i:active) {
            Deck d;
            if (is(i,WIND) && fabsf(future.x-states[i].centre.x)<fabsf(point(toy(i)).x-point(toy(i),1).x)*.5f &&
                fabsf(future.z-states[i].centre.z)<fabsf(point(toy(i)).z-point(toy(i),1).z)*.5f &&
                future.y>fminf(point(toy(i)).y,point(toy(i),1).y)-5 && future.y<fmaxf(point(toy(i)).y,point(toy(i),1).y)+fall) {
                speed=55; break;
            }
            if ((is(i,SOFT) || is(i,SPRING) || is(i,CHUTE)) && surface(i,future,d,40) &&
                future.y>=d.p.y-10 && future.y-d.p.y<fall+85) { speed=55; break; }
        }
    }
}
float carried() { return taken; }
void after(uint8_t* it,bool free) {
    taken=0;
    if (!allowed || !book.count || !it) return;
    Tick t;
    t.free=free;
    t.p=position(it); // JOY beacon
    const unsigned held=raw_input_flags();
    if (beacon::contact(t.p,(held&(tr1::IN_ACTION_CLASSIC|tr1::IN_ACTION_MODERN))!=0,free,air(it),(held&2)!=0)) {
        taken=t.p.y-prior.y;
        set(it,t);
    }
    if (active.empty()) {
        if (hand) { palm::hold({},0); hand=false; }
        her={}; flying=0; gettingUp=0; remember(); publish(); return; // JOY winter
    }
    t.p=position(it);
    if (city::bench::busy() && rope::line().aboard>=0) { // JOY rope. The bench has taken her along.
        const int row=her.under;
        if (row>=0) rope::line().weigh(rope::line().aboard,metre(flat(t.p-states[row].at)));
        rope::line().settled=true;
        jumpWas=actionWas=true;
        remember(); publish(); return;
    }
    const float yaw=field<int16_t>(it,tr1::ITEM_ROT_Y)/angleScale;
    t.face=dir(yaw);
    t.air=air(it) || (falling && fall>0);
    t.v=dir(field<int16_t>(g_base,tr1::RVA_MOVE_ANGLE)/angleScale)*float(field<int16_t>(it,tr1::ITEM_SPEED));
    t.v.y=air(it)?-float(field<int16_t>(it,tr1::ITEM_FALL_SPEED)):-fall;
    const unsigned keys=raw_input_flags();
    t.jump=(keys&tr1::IN_JUMP) && !jumpWas;
    if (keys&tr1::IN_JUMP) her.buffer=5;
    jumpWas=(keys&tr1::IN_JUMP)!=0;
    const auto* iface=field<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    const bool modern=iface && (iface[tr1::IFACE_FLAGS]&2) && *reinterpret_cast<const int*>(iface+tr1::IFACE_SCHEME)!=3;
    const bool pad=iface && *reinterpret_cast<const int*>(iface+tr1::IFACE_PAD_SCHEME)==6;
    const bool action=(keys&(modern || pad?tr1::IN_ACTION_MODERN:tr1::IN_ACTION_CLASSIC))!=0;
    t.action=action && (busy() || !actionWas);
    actionWas=action;
    const float side=clip(float(int((keys&0x808)!=0)-int((keys&0x404)!=0))+raw_input_axis(0)/127.f,-1,1);
    const float forward=clip(float(int(keys&1)-int((keys&2)!=0))+raw_input_axis(1)/127.f,-1,1);
    const P ref=modern?dir(field<int16_t>(g_base,tr1::RVA_MOVE_REF_YAW)/angleScale):t.face;
    t.stick=ref*forward+right(ref)*side;
    t.side=clip(dot(t.stick,right(busy()?her.axis:t.face)),-1,1);
    const auto weatherNow=weather::effective(daylight::clock_ticks().load());
    t.wet=weatherNow.wet>.25f || weatherNow.rate>.05f;
    if (free) for (int i:active) if (is(i,SWITCH) && dist(point(toy(i),1)-t.p)<305) {
        const P d=point(toy(i))-t.p;
        actkey::claim(actkey::Machine,0x700000+i,actkey::off_by(yaw,d.x,d.z),dist(d)/M);
        const auto& holder=actkey::holder();
        if (!busy() && holder.who!=actkey::Nobody && (holder.who!=actkey::Machine || holder.id<0x700000)) t.action=false;
    }
    const P from=t.p;
    step(t);
    if (t.row>=0) {
        if (dist(t.p-from)>1 || t.p.y>from.y+5) {
            cityphys::Walk w;
            w.from[0]=from.x; w.from[1]=from.y; w.from[2]=from.z;
            w.to[0]=t.p.x; w.to[1]=t.p.y; w.to[2]=t.p.z;
            w.who=1;
            const auto hit=cityphys::slide(w);
            if (hit.index!=-400000-t.row && (hit.stuck || hit.kind!=cityphys::NOTHING)) {
                t.p.x=hit.stuck?from.x:hit.pos[0]; t.p.z=hit.stuck?from.z:hit.pos[2];
                if (toy(t.row).flags&winter::sled) { states[t.row].at=t.p; states[t.row].gone=true; } // JOY winter
                if (busy()) leave(t,t.face*20+up(10));
                if (t.air) her.drift={}; // JOY rope
            }
            if (hit.over<1e8f && hit.over>=from.y+745 && t.p.y>hit.over-762) {
                t.p.y=hit.over-762; t.v.y=fminf(0,t.v.y);
            }
        }
        set(it,t);
        rope::line().settled=true; // JOY rope
        const auto& m=toy(t.row); // JOY sound
        const auto& state=states[t.row]; // JOY sound
        float speed=length(t.v)/rate; // JOY sound
        if (m.kind==LIFT) { speed=length(state.delta)/rate; taken=state.delta.y; } // JOY sound
        if (m.kind==BELT) speed=fabsf(m.v[0]); // JOY sound
        if (m.kind==SPIN) speed=fabsf(state.turn)*dist(t.p-point(m))/rate; // JOY sound
        feelsound::ride(m,speed,t.launch && m.kind!=WIND); // JOY sound
    }
    rope::line().settled=true; // JOY rope
    if (free) wonders::contact(t); // JOY wonder
    if (free) nights::contact(t); // JOY night
    if (free) city::folk::contact(t); // JOY folk
    if (free) pose(t);
    else if (hand) { palm::hold({},0); hand=false; }
    remember(); publish();
}

namespace {
void cue(int i,P p,int event) {
    const Toy& m=toy(i);
    const float at[]={p.x,p.y,p.z};
    if (feelsound::toy(m,event,clip(.54f+fall/230),at)) return; // JOY sound
    const char* sound=feelsound::fallback(m,event); // JOY sound
    const float gain=event==1?.054f:m.kind==SOFT?.14f:.19f;
    citysound::play(sound,at,gain,event==1?.9f+her.speed*.0024f:event==2?1.08f:.94f);
    if ((m.flags&SOUND) && !event) citysound::play("clank",at,.085f,1.18f);
}
}
