// JOY climb. All measurements are for the drawn body only. Never feed
// relief, leg placement or anticipation back into the collision step.
namespace {
struct Profile {
    float trunk = -500, knees = -500, hands = -500, need = -500;
    float shin = -500, sill = -500;
    float boot[2] = {-500,-500};
    int source = 0, handSource = 0;
};

Profile profile(Point base,Point face,float palms,float drop) {
    Profile p;
    const auto& map = grain::map;
    if (!facades || !modules || map.links.empty()) return p;
    // A spatial ease starts seven climbing ticks before the shoulder.
    // It works in either direction, also when stopping halfway through.
    const auto sample = [&](float x,float y,float half,float high,float z,int source) {
        const float u = std::fabs(x)-half;
        const float v = std::fabs(y-42)-high-169;
        const float k = std::fabs(y+143)-high-108;
        if (u<=106 && v<=0 && z>p.trunk) { p.trunk=z; if (z>=p.knees) p.source=source; }
        if (u<=155 && k<=0 && z>p.knees) { p.knees=z; if (z>=p.trunk) p.source=source; }
        if (u<=118 && std::fabs(y+183)<=high+63) p.shin=(std::max)(p.shin,z);
        if (u<=118 && std::fabs(y+351)<=high+67) p.sill=(std::max)(p.sill,z);
        if (u<=118 && std::fabs(y-palms)<high+21 && z>p.hands) { p.hands=z; p.handSource=source; }
        for (int i=0;i<2;++i) if (std::fabs(x-(i ? 69 : -69))<half+24 &&
            std::fabs(y+drop+(i ? -18 : 18))<high+26) p.boot[i]=(std::max)(p.boot[i],z);
        const float gap=(std::max)(u-110,(std::min)(v,k));
        if (gap>=144) return;
        const float t=limit(1-gap/144,0,1);
        const float req=(std::max)(v<0 ? z+85 : z+76,
            z+165-limit(k,0,100));
        p.need=(std::max)(p.need,125+(req-125)*t*t*(3-2*t));
    };
    int link=grain::reliefFirst[grain::block(base.z)*grain::across+grain::block(base.x)]; // JOY grid
    while (link>=0) {
        const auto item=grain::reliefLinks[link];
        link=item.next;
        if (item.index>=facade_count) continue;
        const Facade& f=facades[item.index];
        const Point axis{f.along[0],0,f.along[1]}, outward=right(axis);
        if (dot(outward,face)>-.985f || f.cell[0]<=0 || f.cell[1]<=0) continue;
        const Point delta=base-Point{f.o[0],f.o[1],f.o[2]};
        const float d=dot(delta,outward), a=dot(delta,axis), b=delta.y;
        if (d < -45 || d>460 || a < -270 || a>f.cols*f.cell[0]+270 ||
            b < -460 || b>f.rows*f.cell[1]+440) continue;
        if (item.index<grain::fittings.size()) for (const auto& r:grain::fittings[item.index]) {
            if (r.right<a-270 || r.left>a+270 || r.low>b+460 || r.high<b-440) continue;
            sample((r.left+r.right)*.5f-a,(r.low+r.high)*.5f-b,
                   (r.right-r.left)*.5f,(r.high-r.low)*.5f,r.depth-d,r.source);
        }
        constexpr int n=grain::pixels;
        const float dx=f.cell[0]/n, dy=f.cell[1]/n;
        const int x0=(std::max)(0,int((a-270)/dx)), x1=(std::min)(n*f.cols-1,int((a+270)/dx));
        const int y0=(std::max)(0,int((b-440)/dy)), y1=(std::min)(n*f.rows-1,int((b+460)/dy));
        for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;) {
            const size_t cell=size_t(f.grid)+(y/n)*f.cols+x/n;
            if (cell>=module_count) break;
            const size_t tile=(size_t(modules[cell])*n+y%n)*n;
            const int end=(std::min)(x1+1,(x/n+1)*n);
            if (tile+n>map.tiles.size()) { x=end; continue; }
            while (x<end) {
                const int first=x;
                const float z=map.tiles[tile+x%n].z;
                ++x;
                while (x<end && map.tiles[tile+x%n].z==z) ++x;
                if (z>=0) sample((first+x)*.5f*dx-a,(y+.5f)*dy-b,(x-first)*.5f*dx,dy*.5f,z-d,0);
            }
        }
    }
    return p;
}
}

// Of her own legs: thigh and shin make 377 units. With the hips this far out the knee has room in front of her
// and need not go sideways; the toe stands against the wall, so that the ankle is behind the ball.
constexpr float sit_back = 230, ankle_out = 85, leg_span = 366;
constexpr float raised_drop = 196, long_drop = 322, raised_out = 52, long_out = 36;
constexpr float arm_span = 234;                 // shoulder to grip: elbows just off straight, the hand bent over the edge
// Both hands on the edge: how far under it she hangs from long arms, sitting out so far and leaning so.
float under(float out,float half,float t) {
    const float u=.85f*t;
    const float away=out-49*std::sin(u)-142*std::sin(t)+3, wide=(std::max)(0.f,half-59);
    return 46*std::cos(u)+142*std::cos(t)+std::sqrt((std::max)(0.f,arm_span*arm_span-away*away-wide*wide));
}

void Motion::fit(const Space& w) {
    auto& s=stance;
    if (!body_enabled() || turning || grip.h.kind==Rope ||
        (move!=Wall && move!=Hang && move!=Clinging) || (move==Wall && (effort.edge || effort.round))) {
        s={}; return;
    }
    const auto& pins=effort.plants;
    const Point across=right(face);
    const Point centre=move==Wall ? p+spine(face,effort.lean)*390 : pins.hips;
    const float original=dot(grip.at-centre,face);
    const Point base=centre+face*original;
    const bool fresh=!s.live || dot(s.facing,face)<.96f || len(base-s.anchor)>220;
    const Point delta=fresh ? Point{} : base-s.anchor;
    if (fresh) {
        const int knee=side ? side>0 : s.high;
        s={};
        s.high=knee;
        s.lead=knee ? 1.f : -1.f;
    }
    s.live=true; s.facing=face; s.anchor=base;
    const Profile q=profile(base-lift(s.low),face,s.low+(move==Wall ? 250.f : grip.at.y-base.y),312);
    s.chest=q.trunk; s.knee=q.knees; s.palm=q.hands; s.source=q.source; s.handSource=q.handSource;
    const float maxDepth=original+180, footing=original-38; // how far out she can sit; what a boot can still use
    float depth=limit(q.need,original,maxDepth);
    // Before a sill or a pilaster she sits a little further out, so that the one knee can still be up.
    depth=(std::max)(depth,(std::min)(maxDepth,(std::min)(q.knees+232,264.f)));
    s.band=0;
    Point marks[2];
    unsigned have=0;
    for (int i=0;i<2;++i) {
        const float sign=i ? 1.f : -1.f;
        // The raised boot stands under its own hip, the long leg's nearly under the middle of her.
        Point at=base+across*(sign*(i==s.high ? raised_out : long_out))-lift(i==s.high ? raised_drop : long_drop);
        Contact hit;
        const unsigned bit=4u<<i;
        // A projecting lip can put the bare wall another 38 cm behind
        // the hands. Follow it between the pilasters as well.
        const float back=move==Hang ? 184.f : 155.f;
        bool stone=wall_hit(w,at-face*(original+40),at+face*back,hit) && dot(hit.n,face)<-.65f;
        if (!stone && move==Hang) {
            // Test the original pair of contact rays at the edge of a return.
            const Point from=pins.hips+across*(sign*70)-lift(312-sign*10);
            stone=wall_hit(w,from-face*40,from+face*245,hit) && dot(hit.n,face)<-.65f;
            if (!stone && (q.boot[i]<-155 || q.boot[i]>footing)) continue;
        }
        if (move==Wall && !stone && q.boot[i]<-155 && !((pins.fixed|pins.support)&bit)) continue;
        float plane=stone ? dot(at-hit.at,face) : move==Hang ? q.boot[i] : 0;
        if (move==Clinging) plane=(std::max)(plane,0.f);
        // A projection beyond arm's reach belongs on the relocation list.
        // Keep the existing support behind it until the data is corrected.
        if (q.boot[i]<=footing) plane=(std::max)(plane,q.boot[i]);
        if (plane>footing) plane=0;
        marks[i]=at-face*plane;
        // On a pipe she leans away from it on long arms, her boots against the wall.
        depth=(std::max)(depth,(std::min)(maxDepth,plane+(move==Clinging && grip.h.kind==Pipe ? 256.f : sit_back)));
        // If a band projects between knee and ankle, the shin needs
        // more room than either joint alone.
        s.band=(std::max)(s.band,limit((q.shin-plane)/48,0,1));
        depth=(std::max)(depth,(std::min)(maxDepth,q.shin+165+24*s.band));
        have|=bit;
    }
    for (int i=0;i<2;++i) if (have&(4u<<i)) {
        // On a recessed storey the legs can reach further back if a
        // fitting at the waist needs the extra room.
        const float recess=dot(marks[i]-base,face);
        const float reachBack=limit(q.trunk+66+recess,326,362);
        depth=(std::min)(depth,reachBack-recess);
    }
    for (int i=0;i<2;++i) if ((have&(4u<<i)) && depth+dot(marks[i]-base,face)<189)
        marks[i]=marks[i]+face*dot(base-marks[i],face);
    // The old controller already chose the hold. Keep through its
    // compression and recover on the same boot marks.
    if (!fresh) {
        const float previous=s.depth+dot(delta,face);
        depth=limit(depth,previous-13,previous+24);
    }
    s.depth=depth;
    // One knee up, one leg long, as people stand on a wall when they have time to look about. On the way
    // up the long leg is the next to step; on the way down the raised one.
    // The further out she sits the more she leans in, but not into a lamp or a sign before her chest.
    // Going up a wall the arms are bent, and the back is upright.
    const float in=(std::min)(limit((depth-118)/265,.10f,move==Wall ? .26f : move==Clinging ? .20f : .50f),std::asin(limit((depth-104-q.trunk)/190,0,.48f)));
    s.lean=fresh ? in : s.lean+limit(in-s.lean,-.07f,.05f);
    float low=move==Wall ? 44.f : move==Clinging ? 14.f : 0.f;
    if (move==Hang && (pins.fixed&3)==3) {
        const Point hands=(pins.point[0]+pins.point[1])*.5f;
        const float half=std::fabs(dot(pins.point[1]-pins.point[0],across))*.5f;
        low=limit(under(depth+dot(hands-base,face),half,s.lean)-(hands.y-base.y),-46,72);
    }
    s.low=fresh ? low : s.low+limit(low-s.low,-10,10);
    const auto below=[&](int i) { return base.y-s.low-s.sole[i].y; };
    if (!fresh && (s.fixed&12)==12 && !s.step[0] && !s.step[1]) {
        if (delta.y>.5f && below(1-s.high)>long_drop+16) s.high=1-s.high;
        else if (delta.y<-.5f && below(s.high)<raised_drop-24) s.high=1-s.high;
    }
    s.lead+=limit((s.high ? 1.f : -1.f)-s.lead,-.2f,.2f);
    // A knee raised before such a thing would be in it: there both legs are long.
    const float straight=limit((q.knees+236-depth)/52,0,1);
    float drop[2];
    for (int i=0;i<2;++i) {
        drop[i]=i==s.high ? raised_drop+straight*110 : long_drop;
        if (!(have&(4u<<i))) continue;
        const float gap=dot(marks[i]-base,face)+depth-ankle_out;
        drop[i]=(std::min)(drop[i],std::sqrt((std::max)(0.f,leg_span*leg_span-gap*gap))-14);
        drop[i]=s.low+(std::max)(drop[i],128.f);
    }
    for (int i=0;i<2;++i) {
        const unsigned bit=4u<<i;
        if (move==Wall && effort.lunge) {
            // Peel off the old marks, float clear, return to the lower
            // support as the same lunge decelerates. No airborne pins.
            const float t=float(effort.lunge)/flight_ticks;
            const float arch=4*t*(1-t);
            const Point air=base+across*(i ? 69.f : -69.f)-lift(i ? 348.f : 365.f)-face*(depth-55);
            Point goal=air;
            if (have&bit) {
                marks[i].y=base.y-drop[i];
                goal=marks[i]+(air-marks[i])*arch;
            }
            if (t>.5f && !fresh && ((s.fixed&bit) || effort.lunge<flight_ticks-1))
                goal=s.sole[i]+(goal-s.sole[i])*(1-t)*2;
            const float lip=(std::min)(depth-30,q.sill+18);
            goal=goal-face*(std::max)(0.f,lip-dot(base-goal,face));
            s.sole[i]=goal;
            s.fixed&=~bit; s.step[i]=0;
            continue;
        }
        if (!(have&bit)) { s.fixed&=~bit; s.step[i]=0; continue; }
        const float gap=dot(marks[i]-base,face)+depth-ankle_out;
        if (gap>330) { s.fixed&=~bit; s.step[i]=0; continue; }
        marks[i].y=base.y-drop[i];
        const bool rungs=move==Clinging && column.pitch>0;
        if (rungs) {
            if (marks[i].y<column.a.y) { s.fixed&=~bit; s.step[i]=0; continue; }
            marks[i].y=column.rung(marks[i].y);
        }
        if (!(s.fixed&bit)) {
            s.sole[i]=marks[i]; s.fixed|=bit; s.step[i]=0;
        } else if (!s.step[i] && !load.gather) {
            const Point shift=marks[i]-s.sole[i];
            const float travel=len(delta);
            if ((std::fabs(dot(shift,across))>23 || std::fabs(shift.y)>(travel<1 ? 12 : 24) ||
                std::fabs(dot(shift,face))>26) && (!s.step[1-i] || len(shift)>46)) {
                s.start[i]=s.sole[i];
                s.goal[i]=marks[i]+across*limit(dot(delta,across)*2,-34,34)+lift(rungs ? 0.f : limit(delta.y*2,-38,38));
                s.step[i]=rungs ? travel>11 ? 5 : 7 : travel>11 ? 2 : 4;
                s.ticks[i]=s.step[i];
            }
        }
        if (s.step[i]) {
            const float u=1-float(s.step[i]-1)/s.ticks[i];
            const float smooth=u*u*(3-2*u);
            s.sole[i]=s.start[i]+(s.goal[i]-s.start[i])*smooth-face*(64*u*(1-u));
            --s.step[i];
        }
    }
}
