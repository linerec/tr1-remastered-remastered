#include "city_deep_air.h"
#include "city_deep_folk.h"
#include <algorithm>

namespace trmod { namespace city { namespace deep {
namespace {
constexpr float pi = 3.14159265f, kMouth = 44, kBody = .24f;       // kMouth: so far from the middle of a platform the tunnel is all there is to see
constexpr float kCruise = 13.6f, kRideZ = kRideMiddle;                            // kd_ride: the middle of its floor
constexpr float kStep = .4f;                                                 // of a moving stair, along x
float sign(float x) { return x < 0 ? -1.f : 1.f; }
}

void Travel::settle() {
    for (int l = 0; l < kLines; ++l) {
        const Train t = run(l, clock);
        if (t.serial == number_[l]) continue;
        number_[l] = t.serial;
        const float began=hour-t.phase*rate/3600;
        goes[l] = !shut(began<0 ? began+24 : began) || (aboard && !tunnel && l==line);
    }
}
void Travel::step(float dt) {
    carried = Spot(); pushed = sill = struck = risen = false; cut = Cut(); minutes = 0; noise = say = nullptr; bed = near_ = -1; coming = -1;
    clock += dt;
    say_ -= dt;
    settle();
    const bool strikes = hour_was_ > 23 && hour < 1;
    hour_was_ = hour;
    midnight = strikes ? 0.f : midnight >= 0 && midnight < kGhostGone + 2 ? midnight + dt : -1.f;
    if (hour > 1 && hour < 23) midnight = -1;
    const float dx = her.x - before_.x, dz = her.z - before_.z;
    if (down) { lies(); if (room>=0 && cut.room<0) heard(); before_ = cut.room>=0 ? cut.to : her; if (down>0 || cut.room>=0 || room<0) return; }
    if (room<0 || room>=kRooms) { leave(); before_ = her; return; }
    if (tunnel) through(dt);
    else {
        if (room == Ride) { room = -1; before_ = her; return; }
        if (room != High && !aboard) stairs(dt);
        if (room == Hall || room == High) gates();
        if (aboard) ride(dt, dx, dz); else if (room != Hall) edges();
    }
    if (cut.room < 0) heard();
    before_ = cut.room >= 0 ? cut.to : Spot{her.x + carried.x, her.y + carried.y, her.z + carried.z};
}

void Travel::stairs(float dt) {
    if (night()) return;
    if (room>=South) {
        for (int i=0;i<8;++i) {
            const auto& r=layout[room].stairs[i];
            const float dx=r.top.x-r.foot.x,dz=r.top.z-r.foot.z,dy=r.top.y-r.foot.y;
            const float x=her.x-r.foot.x,z=her.z-r.foot.z,d=std::hypot(dx,dz);
            if (d<1 || std::fabs(x*dz-z*dx)>.54f*d) continue;
            const float u=(x*dx+z*dz)/(d*d);
            if (u<0 || u>1 || std::fabs(her.y-r.foot.y-u*dy)>.43f) continue;
            const float step=(i%2 ? 1.f : -1.f)*kStairPace*dt/d;
            carried={dx*step,dy*step,dz*step}; break;
        }
        return;
    }
    if (std::fabs(her.x) > kStairTop || std::fabs(her.y - stair_height(her.x)) > .7f) return;
    for (int i = 0; i < 3; ++i)
        if (std::fabs(her.z - kStairZ[i]) < .56f) {
            const float d = stair_way(i, hour) * kStairPace * dt;
            carried.x += d;
            carried.y += stair_height(her.x + d) - stair_height(her.x);
        }
}
// The lattice keeps people out. Whoever is still inside finds the wicket of the collector's box open.
void Travel::gates() {
    if (!night() || std::fabs(her.y) > 2.4f) return;
    if (room == High) {                                     // over the mouth of the bay with the lift and the stairs
        if (std::fabs(her.x - kBay[0]) < kBay[1] && her.z < kHighWall + .42f && her.z > kHighWall - .1f && before_.z > kHighWall + .2f) {
            her.z = kHighWall + .42f; pushed = true;
            if (say_ <= 0) { say = "kd_shut"; say_ = 20; }
        }
        return;
    }
    if (std::fabs(her.z) > 7.3f) return;
    if (her.x > kGates - .1f && her.x < kGates + .42f && before_.x > kGates + .2f) { her.x = kGates + .42f; pushed = true; if (say_ <= 0) { say = "kd_shut"; say_ = 20; } }
}

// In a car: benches along both walls, room to stand at the doors, walls at its ends. x along the car, z across.
void Travel::inside_car(float& x, float& z, bool open) const {
    x = clamp(x, -7.25f, 7.25f);
    const float d = std::fabs(std::fabs(x) - kDoor);
    const float most = open && d < .52f ? 9.f : d < .80f ? 1.04f : .46f;
    if (std::fabs(z) > most) {
        // From the way to the doors one slides along the end of the bench, not through it.
        if (std::fabs(z) > .62f && d < 1.1f && most < .5f) x = sign(x) * (kDoor + sign(std::fabs(x) - kDoor) * .79f);
        else z = sign(z) * most;
    }
}

namespace line {
void elsewhere() {}          // The next region can be opened here, under the fade.
}

// Seconds until the front of the next train of line l is at x, from the middle of its platform.
float Travel::due(int l, float x) const {
    const float a=ahead_of(l), half=kCars*kCar*.5f, on=x*a;
    const Train t=now(l);
    const auto front=[&](float far_) { return far_<=0 ? kStop-std::sqrt(-2*far_/kPull) : kGo+std::sqrt(2*far_/kPull); };        // its phase when its middle is there
    const float first=(std::max)(0.f,front(on-half)), last=front(on+half);
    if (t.there && t.phase>=first && t.phase<=last) return 0;
    if (goes[l] && t.phase<first) return first-t.phase;
    const float wait=kEvery-t.phase+first, then=hour+(kEvery-t.phase)*rate/3600;
    return shut(then>=24 ? then-24 : then) ? -1.f : wait;
}
void Travel::edges() {
    constexpr float half=kCars*kCar*.5f, wide=kCarWide*.5f+kBody;
    for (int l=firstLine(room); l<lastLine(room); ++l) {
        const TrackBed& r=rail(l);
        const float z=her.z-r.p.z, y=her.y-r.p.y, x0=her.x-r.p.x;
        if (y < -1.6f || y > 2.2f || std::fabs(x0)>kReach+1 || std::fabs(z)>2.9f) continue;
        const float was_x=before_.x-r.p.x, was_z=before_.z-r.p.z;
        const float side=r.both ? sign(was_z) : r.side;
        const bool low=y<-.3f;
        const Train t=now(l);
        if (std::fabs(z)>r.gap && !low) from_=sign(z);
        (low ? bed : near_)=l;
        coming=due(l,x0);
        if (!low && r.by(her.x) && !night() && !ends(l) && r.opens(z) && t.there && !t.speed && t.door>.55f)
            for (int k=0;k<2*kCars;++k) {
                const float x=r.p.x+car(k/2)+(k%2 ? kDoor : -kDoor), d=her.x-x;
                if (std::fabs(d)>.62f) continue;
                sill=true;
                if (std::fabs(d)>.5f) { her.x=x+sign(d)*.5f; pushed=true; }
                if (std::fabs(z)>1.12f) return;
                aboard=true; line=l; serial=t.serial;
                ahead=l%2 ? kCars-1-k/2 : k/2;
                in_x=(her.x-r.p.x-car(k/2))*ahead_of(l); in_z=z*ahead_of(l);
                return;
            }
        const float off=x0-t.x;
        if (t.there && std::fabs(off)<half+kBody) {
            const bool ahead_=std::fabs(was_x-t.x)>=half+kBody-(t.speed/30+.05f);          // a moment ago it had not reached her
            // JOY inside: once the leaves meet, the sill no longer leads into the car.
            // Keep the last step supported until both boots are back on the platform.
            if (!low && !t.speed && r.opens(was_z) && std::fabs(was_z)>=1.1f && std::fabs(was_z)<r.gap &&
                std::fabs(z)<r.gap+kBody && std::fabs(her.z-before_.z)<.4f) {
                const float back=(std::min)(r.gap+kBody,(std::max)(std::fabs(z),std::fabs(was_z)+.13f));
                her.z=r.p.z+side*back; pushed=true; sill=back<r.gap;
                return;
            }
            if (!low && std::fabs(was_z)>=r.gap && !(ahead_ && std::fabs(z)<wide)) {        // she stands on the platform: its side is a wall
                if (std::fabs(z)<r.gap+kBody) { her.z=r.p.z+side*(r.gap+kBody); pushed=true; }
                return;
            }
            if (std::fabs(z)<wide) {
                if (t.speed>1) {
                    struck=true; over_=l; blow={ahead_of(l)*(t.speed*1.15f+2),0,sign(z)*.6f};
                    if (mortal) { down=1; fell=room; if (from_==0 || !r.opens(from_)) from_=r.side; }
                } else if (ahead_) { her.x=r.p.x+t.x+sign(off)*(half+kBody); pushed=true; }
                return;
            }
        }
        // Where the tunnel goes on she does not.
        if (std::fabs(x0)>kReach-.4f) { her.x=r.p.x+sign(x0)*(kReach-.4f); pushed=true; }
        return;
    }
}
Spot Travel::beside(int l, float at_, float side) const {
    const TrackBed& r=rail(l);
    float x=car(0)-kDoor;
    for (int k=0;k<2*kCars;++k) {
        const float d=car(k/2)+(k%2 ? kDoor : -kDoor);
        if (std::fabs(d)<26 && (std::fabs(x)>=26 || std::fabs(d-at_)<std::fabs(x-at_))) x=d;
    }
    return {r.p.x+x,r.p.y,r.p.z+side*(r.gap+.95f)};
}
// Under the train: a second to see it, a second of nothing, and the platform again, before a door where the way is always clear.
void Travel::lies() {
    constexpr int kDark=11, kBlack=27, kUp=50, kBack=24;
    if (down<0) { ++down; dark=ease(float(-down)/kBack); return; }
    if (room<0) { down=0; dark=0; risen=true; return; }                     // another scene took her away
    ++down;
    dark=ease(float(down-kDark)/(kBlack-kDark));
    if (down<kUp) return;
    cut.room=fell; cut.to=beside(over_,her.x-rail(over_).p.x,from_);
    risen=true; down=-kBack; dark=1;
}

void Travel::ride(float, float dx, float dz) {
    const Train t=now(line);
    const TrackBed& r=rail(line);
    const float a=ahead_of(line);
    const int c=line%2 ? kCars-1-ahead : ahead;
    const bool open=t.speed==0 && t.door>.55f;
    if (ends(line) && t.phase>=kClose-2 && t.phase<kGo) {
        // Last call. Set her down outside the nearer pair of leaves before they shut.
        cut.room=room; cut.to={r.p.x+car(c)+a*sign(in_x)*kDoor,r.p.y,r.p.z+r.side*(r.gap+.85f)};
        aboard=false; say="kd_end"; return;
    }
    in_x+=dx*a; in_z+=dz*a;
    const float x0=in_x,z0=in_z;
    inside_car(in_x,in_z,open && r.opens(in_z*a));
    pushed=x0!=in_x || z0!=in_z;
    const float x=r.p.x+t.x+car(c)+in_x*a;
    if (std::fabs(her.y-r.p.y)>2.5f || std::fabs(her.z-r.p.z-in_z*a)>4 || std::fabs(her.x-x)>6) { leave(); return; }
    if (pushed) { her.x+=(in_x-x0)*a; her.z+=(in_z-z0)*a; }
    if (open && std::fabs(in_z)>1.24f) { aboard=false; sill=true; return; }
    carried.x=x-her.x;
    if (round()) dark=ease((t.phase-kGo-9)/2.6f);
    if ((x-r.p.x)*a<kMouth) return;
    tunnel=true; outside=false;
    gone=way=0; speed=pace=t.speed;
    departure=clock-(t.phase-kGo);
    arrival=departure+stops[stretch(line)].seconds;
    if (!full) {
        const double until=offset(next(line))-offset(line)+kStop-kGo;
        arrival=departure+until+std::ceil((38-until)/kEvery)*kEvery;
    }
    carried=Spot();
    cut.room=Ride; cut.to={in_x,0,kRideZ+in_z}; cut.turn=a<0 ? pi : 0.f;
}

void Travel::through(float dt) {
    in_x=her.x; in_z=her.z-kRideZ;
    inside_car(in_x,in_z,false);
    if (her.x!=in_x || std::fabs(her.z-kRideZ-in_z)>.0001f) { her.x=in_x; her.z=kRideZ+in_z; pushed=true; }
    gone+=dt;
    const int to=next(line);
    const float a=ahead_of(to), middle=car(ahead)+in_x;
    const float back=std::sqrt(2*(kMouth+middle)/kPull);
    const float remain=float(arrival-clock), end=remain-back;
    speed=(pace+(kCruise-pace)*ease(gone/6))*ease(end/6)+kPull*back*(1-ease(end/6));
    way+=speed*dt;
    if (round()) {
        const float elapsed=float(clock-departure);
        dark=ease((elapsed-9)/2.6f)*ease((remain-12)/3);
        if (!outside && elapsed>=12) {
            outside=true;
            if (!timed) { line::elsewhere(); minutes=40; }
            serial=run(to,arrival).serial;
        }
    }
    if (end>0) return;
    // No correction of the master clock. The train at the destination is already ours.
    tunnel=false; line=to; goes[to]=true;
    const Train t=now(to);
    serial=t.serial; dark=0;
    const Spot p=rail(to).p;
    cut.room=platform(to);
    cut.to={p.x+t.x+a*middle,p.y+kCarFloor,p.z+in_z*a};
    cut.turn=a<0 ? pi : 0.f;
    for (int l=0;l<kLines;++l) was_[l]=now(l).phase;
}

void Travel::heard() {
    if (tunnel) return;
    for (int l=firstLine(room); l<lastLine(room); ++l) {
        const Train t=now(l);
        const float was=was_[l];
        was_[l]=t.phase;
        if (!t.there || (aboard && l!=line) || (room==Hall && her.y>=1)) continue;
        at=rail(l).p; at.y+=1.4f; at.x=clamp(her.x,-30.f,30.f);
        const auto passes=[&](float p){return was<p && t.phase>=p && t.phase-was<1;};
        if (passes(kStop-2.2f)) noise="air_brake";
        if (passes(kOpen)) { noise="lift_doors"; say=ends(l) ? "kd_end" : aboard ? stops[l/2].at : stops[next(l)/2].next; }
        if (passes(kClose-3)) { noise="whistle_guard"; if (aboard) say=ends(l) ? "kd_end" : "ku_close"; }
        if (passes(kClose+.9f)) noise="slam_train";
        if (passes(kGo+2) && aboard) say=round() ? (l%2 ? "kd_out_w" : "kd_out_e") : stops[next(l)/2].next;
    }
}

void mood(const Travel& t, Room room, float night, float& lamps, float& day) {
    const bool square = room <= Deep, ghost = room<=High && t.midnight >= 0;
    lamps = room == Ride ? 1.f : t.night() ? (room == Hall ? .3f : ghost ? (t.glad ? .07f : .02f) : room == Deep ? .11f : .16f) : square ? 1 - .32f * night : 1.f;
    day = !square ? 1.9f : t.night() ? .01f : 2.24f - 1.98f * night;
}
void dress(const Travel& t, Room room, std::vector<Put>& out) {
    constexpr float kTick = 1.f/30;
    Spot go;                                                                 // of what is put next: its step
    const auto put = [&](const char* name, float x, float y, float z, float yaw = 0, float tilt = 0, float scale = 1) { out.push_back({name, {x, y, z}, yaw, tilt, scale, go}); };
    const auto cars = [&](const Train& q, const Train& before, float y, float z, bool both, float side, float ahead) {        // z in the room's axes
        const float along = before.there && std::fabs(q.x-before.x)<3 ? q.x-before.x : 0.f, opened = before.there ? q.door-before.door : 0.f;
        go = {along,0,0};
        if (q.ghost) y -= car_sink(t.midnight);
        for (int i = 0; i < kCars; ++i) {
            const float x = q.x + car(i);
            put(q.ghost ? t.glad ? "kd_glad_car" : "kd_ghost_car" : "kd_car", x, y, z);
            for (int d = -1; d <= 1; d += 2)
                for (int s : {-1,1}) {
                    const float wide = kDoorWide * .487f * (both || s==side), o = wide*q.door, turn = s < 0 ? pi : 0.f;
                    go.x = along - s*wide*opened;
                    put(q.ghost ? t.glad ? "kd_glad_l" : "kd_ghost_l" : "kd_leaf_l", x + d * kDoor - s * o, y, z + s * 1.38f, turn);
                    go.x = along + s*wide*opened;
                    put(q.ghost ? t.glad ? "kd_glad_r" : "kd_ghost_r" : "kd_leaf_r", x + d * kDoor + s * o, y, z + s * 1.38f, turn);
                }
        }
        go.x = along;
        const char* const front = q.ghost ? t.glad ? "kd_glad_front" : "kd_ghost_front" : "kd_front";
        put(front, q.x + car(ahead > 0 ? kCars - 1 : 0), y, z, ahead > 0 ? 0.f : pi);
        put(front, q.x + car(ahead > 0 ? 0 : kCars - 1), y, z, ahead > 0 ? pi : 0.f);
        go = {};
    };
    const bool ghost_here = t.behind_gate() && t.midnight >= 0;
    if (room>=South) {
        const Layout& plan=t.layout[room];
        for (const auto& m:plan.clocks) {
            put("kd_hour",m.p.x,m.p.y,m.p.z,m.yaw,-t.hour*pi/6);
            put("kd_min",m.p.x,m.p.y,m.p.z,m.yaw,-t.hour*2*pi);
        }
        for (int i=0;i<8;++i) {
            const auto& r=plan.stairs[i];
            const float dx=r.top.x-r.foot.x,dz=r.top.z-r.foot.z,d=std::hypot(dx,dz);
            if (d<1) continue;
            const float u=float(std::fmod(t.clock*kStairPace,double(kStep))), v=t.night() ? 0.f : (i%2 ? 1.f : -1.f)*kStairPace*kTick/d;
            go={dx*v,(r.top.y-r.foot.y)*v,dz*v};
            for (float x=t.night()?0.f:i%2?u:kStep-u; x<d; x+=kStep)
                put("kd_step",r.foot.x+x*dx/d,r.foot.y+x*(r.top.y-r.foot.y)/d+.028f,r.foot.z+x*dz/d,std::atan2(-dz,dx));
        }
        go={};
        const auto& path=plan.belt;
        float length=0;
        for (size_t j=0;j<path.size();++j) {
            const Spot a=path[j].p,b=path[(j+1)%path.size()].p;
            length+=std::hypot(a.x-b.x,a.z-b.z);
        }
        constexpr const char* cases[]={"kd_belt_case_1","kd_belt_case_2","kd_belt_case_3","kd_belt_case_4","kd_belt_case_5","kd_belt_case_6"};
        for (int i=0;i<24 && length>1;++i) {
            float x=float(std::fmod(t.clock*.67+i*length/24,length));
            for (size_t j=0;j<path.size();++j) {
                const Spot a=path[j].p,b=path[(j+1)%path.size()].p;
                const float d=std::hypot(a.x-b.x,a.z-b.z);
                if (x>=d) { x-=d; continue; }
                const float u=x/d, v=.67f*kTick/d;
                go={(b.x-a.x)*v,(b.y-a.y)*v,(b.z-a.z)*v};
                put(i%4 ? cases[i%6] : "kd_belt",a.x+u*(b.x-a.x),a.y+u*(b.y-a.y),a.z+u*(b.z-a.z),path[j].yaw);
                break;
            }
        }
        go={};
        if (plan.seal.size()>=2) {
            const float u=float(std::fmod(t.clock,119.))/33;
            const Spot a=plan.seal[0].p,b=plan.seal[1].p;
            go={(b.x-a.x)*kTick/33,(b.y-a.y)*kTick/33,(b.z-a.z)*kTick/33};
            if (u<1) put("kd_seal",a.x+u*(b.x-a.x),a.y+u*(b.y-a.y)+.21f*std::sin(u*21),a.z+u*(b.z-a.z),plan.seal[0].yaw);
            go={};
        }
    }
    if (room!=Ride && room!=Hall) {
        for (int l=firstLine(room);l<lastLine(room);++l) {
            const TrackBed& r=t.rail(l);
            Train q=ghost_here && (l==1 || l==2) ? ghost(t.midnight) : t.now(l);
            Train before=q.ghost ? ghost(t.midnight-kTick) : run(l,t.clock-kTick);
            if (q.ghost && l==1) { q.x=-q.x; before.x=-before.x; }
            q.x+=r.p.x; before.x+=r.p.x;
            const float z=r.p.z-(room==Deep ? kFrom[Deep][2] : 0.f), y=room==Deep ? 0.f : r.p.y;
            if (q.there) cars(q,before,y,z,r.both,r.side,Travel::ahead_of(l));
            if (!ghost_here) for (int i=l-firstLine(room);i<3;i+=lastLine(room)-firstLine(room)) {
                const float pitch=room==Deep || room==Ocean || room==Dock ? .58f : .59f;
                const float x=-32+(i==0 ? 40 : i==1 ? 72 : 50)*pitch+(pitch==.58f ? .41f : .585f);
                const float out_=mouse_out(t,l,x);
                if (out_<=0) continue;
                const float time=float(std::fmod(t.clock+i*1.57,5.6));
                const float run_=ease((time-.6f)*3)-ease((time-2.9f)*2);
                const float side=(i ? -1.f : 1.f)*r.side;
                const float across=side*(1.79f-out_*(1.5f+.61f*run_));
                const float height=-.814f+.235f*ease((.18f-std::fabs(std::fabs(across)-.72f))/.15f)
                    +.22f*ease((.18f-std::fabs(std::fabs(across)-1.29f))/.15f);
                const bool back=out_<1 ? q.phase<kGo || !q.there : time>2.73f;
                put("ku_mouse",r.p.x+x,y+height,z+across,(back ? -side : side)*pi*.5f+.21f*std::sin(time*7),0,.83f);
            }
            if (t.full) {
                const float swing=Draft(t,l).wind*(.008f+.007f*std::sin(float(std::fmod(t.clock,960.))*2.7f+l));
                put(l%2 ? "kd_routes1" : "kd_routes0",r.p.x+5.2f*swing,y+3.46f,z+r.side*1.91f,r.side<0 ? pi : 0.f,r.side*swing);
            }
        }
    }
    if (room == Deep) {
        // The steps: the upper half of every stair is looked at from the hall, which draws nothing below its floor; so they are all here.
        for (int i = 0; i < 3; ++i) {
            const float w = Travel::stair_way(i, t.hour), run = t.night() ? 0.f : float(std::fmod(t.clock * kStairPace, double(kStep)));
            const float v = t.night() ? 0.f : w * kStairPace * kTick;
            go = {v, -v * kFloor / (kStairTop - kStairFoot), 0};
            for (float x = kStairFoot + (w > 0 ? run : kStep - run); x < kStairTop; x += kStep)
                put("kd_step", x, Travel::stair_height(x) - kFloor, kStairZ[i] - kFrom[Deep][2]);
        }
        go = {};
    } else if (room == High) {
        if (t.full) put("kd_cross",-17.74f,1.585f,-2.19f,pi);
        if (t.night()) put("kd_lattice", kBay[0], 0, kHighWall + .12f, -pi * .5f);              // its ends are behind the tiles on both sides
        put("kd_door", 29.58f, 0, -4.51f, pi);
        for (int c = 0; c < 2; ++c) for (int f = -1; f <= 1; f += 2) {                          // two clocks across the platform
            const float x = c ? 16.f : -8.f, a = f * pi / 2;
            put("kd_hour", x + f * .18f, 3.537f, -8.521f, a, -t.hour * pi / 6, .45f);
            put("kd_min", x + f * .18f, 3.537f, -8.521f, a, -t.hour * 2 * pi, .45f);
        }
    } else if (room == Hall) {
        const float z = -kFrom[Hall][2];
        if (t.night()) put("kd_lattice", kGates, 0, z);
        for (int f = 0; f < 4; ++f) {
            const float a = f * pi / 2;
            put("kd_hour", std::sin(a) * 1.23f, 13, z + std::cos(a) * 1.23f, a, -t.hour * pi / 6);
            put("kd_min", std::sin(a) * 1.23f, 13, z + std::cos(a) * 1.23f, a, -t.hour * 2 * pi);
        }
    } else if (room == Ride && t.tunnel) {
        // The tunnel goes by, both walls of it; on the way between the two stations a stop at which nobody has got in or out for years.
        const float halt = 14.5f * kCar;                                                      // two lengths of the wall are left out for it
        const int section=stretch(t.line);
        constexpr const char* panels[]={"kd_next0","kd_next1","kd_next2","kd_next3","kd_next4","kd_next5"};
        if (t.full) for (int s : {-1,1}) for (int i : {-1,1})
            put(panels[t.next(t.line)/2],i*kDoor,2.162f,kRideMiddle+s*1.152f,s>0 ? pi : 0.f);
        const bool passing=t.full && (section==1 || section==4) && std::fabs(t.way-190)<53;
        if (passing) {
            Train q, before; q.x=2*(190-t.way); before.x=q.x+2*t.speed*kTick; before.there=true;
            cars(q,before,-.06f,kRideMiddle-3.9f,true,1,-1);
        }
        go={-t.speed*kTick,0,0};
        const bool closed = section==0 && std::fabs(halt - t.way) < 46;
        for (int i = -2; i <= 2; ++i) {
            const float x = i * kCar + kCar - std::fmod(t.way, kCar);
            put("kd_bed", x, -.06f, kRideMiddle);
            if (passing) {                                                                   // the other bore lies open beside this one for so long
                put("kd_bed", x, -.06f, kRideMiddle-4.65f);
                put("kd_wall", x, 0, -8.69f);
            }
            for (int s = -1; s <= 1; s += 2) {
                if (closed && s < 0 && std::fabs(x - (halt - t.way)) < kCar * .9f) continue;
                if (s<0 && passing) continue;
                const char* wall=!t.full ? "kd_wall" : section==3 && std::fabs(t.way+x-187.2f)<1 ? "kd_tide" : section==2 || section==5 ? "kd_bricks" : "kd_wall";
                put(wall, x, 0, s < 0 ? -4.04f : .58f, s < 0 ? 0.f : pi);
            }
        }
        const float lamps = t.round() ? 36.f : 12.f;                                          // few out there
        for (int i = -2; i <= 2; ++i) {
            const float x = i * lamps + lamps - std::fmod(t.way, lamps);
            put("kd_lampgo", x + lamps * .5f, 0, .58f, pi);
            if (!passing && (!closed || std::fabs(x - (halt - t.way)) > 15.6f)) put("kd_lampgo", x, 0, -4.04f);
        }
        if (closed) put("kd_ghosthalt", halt - t.way, 0, -3.5f);
    }
}

float seen_past(const Travel& t, int room, const Spot& a, const Spot& b) {
    float open=1;
    const auto stop=[&](float k) { open=(std::min)(open,clamp(k)); };
    if (t.aboard || t.tunnel) {
        const int c = t.line%2 ? kCars - 1 - t.ahead : t.ahead;
        const float x = t.tunnel ? 0.f : t.rail(t.line).p.x + t.now(t.line).x + car(c), z = t.tunnel ? kRideZ : t.rail(t.line).p.z, y = t.tunnel ? 0.f : t.rail(t.line).p.y;
        const float lo[3] = {x - 7.35f, y + .3f, z - 1.08f}, hi[3] = {x + 7.35f, y + 2.14f, z + 1.08f}, from[3] = {a.x,a.y,a.z}, to[3] = {b.x,b.y,b.z};
        for (int i = 0; i < 3; ++i) {
            const float d = to[i] - from[i];
            if (d > 1e-4f && to[i] > hi[i]) stop((hi[i] - from[i]) / d);
            if (d < -1e-4f && to[i] < lo[i]) stop((lo[i] - from[i]) / d);
        }
        return open;
    }
    for (int l=firstLine(room); l<lastLine(room); ++l) {            // the train that stands there or comes by is a wall
        const Train q=t.now(l);
        if (!q.there) continue;
        const Spot& p=t.rail(l).p;
        const float lo[3]={p.x+q.x-kCars*kCar*.5f,p.y-1,p.z-1.5f}, hi[3]={p.x+q.x+kCars*kCar*.5f,p.y+2.9f,p.z+1.5f}, from[3]={a.x,a.y,a.z}, to[3]={b.x,b.y,b.z};
        float in=0, out=1;
        for (int i=0;i<3;++i) {
            const float d=to[i]-from[i];
            if (std::fabs(d)<1e-5f) { if (from[i]<lo[i] || from[i]>hi[i]) out=-1; continue; }
            const float u=(lo[i]-from[i])/d, v=(hi[i]-from[i])/d;
            in=(std::max)(in,(std::min)(u,v)); out=(std::min)(out,(std::max)(u,v));
        }
        if (in>0 && in<out) stop(in);
    }
    return open;
}
} } }
