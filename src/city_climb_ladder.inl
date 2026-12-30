// A ladder has a front, including when it is free standing. Keep the
// capsule outside the uprights even when there is a projecting sill.
namespace {

Point rung_at(const Hold& h, float y) {
    return along(h,limit((y-h.a.y)/(std::max)(1.f,h.b.y-h.a.y),0,1));
}

bool ladder_space(const Space& w, Point from, Point at, Point n, float hand, Point& feet, const Hold& h) {
    // Lean past the end of a handrail while keeping both hands on the irons.
    for (float offset : {0.f,-68.f,68.f}) for (float d : {126.f,154.f,188.f,222.f,264.f,305.f}) {
        Point q = at+n*d+right(n)*offset-lift(hand);
        const Point boot = rung_at(h,q.y);
        q = q+n*(std::max)(0.f,d-dot(q-boot,n));
        if (!fits(w,q) || !clear(w,from+lift(380),q+lift(380))) continue;
        // The last few centimetres are the thickness of the rung itself.
        const float below=(std::min)(hand*.3f,108.f);
        const Point shoulder=q+lift(hand*.55f);
        if (!clear(w,shoulder,rung_at(h,at.y-below)+n*56) &&
            !clear(w,shoulder,rung_at(h,at.y)+n*56) &&
            !clear(w,shoulder,rung_at(h,at.y-below*2)+n*56)) continue;
        feet = q;
        return true;
    }
    return false;
}

// A kerb in front of the last rung can leave the soles a few inches
// from the first safe step. Look for a supported boot, not a free fall.
bool ladder_floor(const Space& w,Point p,Point n,Point& feet) {
    if (!w.floor_y || !w.floor) return false;
    for (float d : {0.f,54.f,108.f,170.f,226.f,-48.f}) {
        Point q=p+n*d;
        q.y=w.floor_y(q,55);
        if (q.y>p.y+55 || p.y-q.y>155 || !fits(w,q) || !w.floor(q)) continue;
        if (!clear(w,p+lift(380),q+lift(380))) continue;
        feet=q;
        return true;
    }
    return false;
}

// Clear the sill before moving the boots in over the deck.
bool over_lip(const Space& w,Point at,Point n,Point deck,Point& above) {
    float y=(std::max)(deck.y,at.y)+6;
    if (w.floor_y) {
        // A pitched roof often has a raised coping between the two.
        for (float d : {-218.f,-135.f,0.f,96.f,192.f,288.f}) {
            if (d>dot(at-deck,n)) break;
            const float edge=w.floor_y(at-n*d,444);
            if (edge<at.y+445) y=(std::max)(y,edge+6);
        }
    }
    Point to{deck.x,y,deck.z};
    if (!clear(w,deck+lift(360),to+lift(360))) return false;
    for (float d : {140.f,188.f,230.f,270.f,330.f,395.f}) {
        above=at+n*d; above.y=y;
        if (fits(w,above) && clear(w,above+lift(24),to+lift(24)) &&
            clear(w,above+lift(540),to+lift(540))) return true;
    }
    return false;
}

bool ladder_exit(const Space& w,const Grip& g,Point& exit) {
    if (!w.floor || !(g.h.flags&Top) || (g.h.flags&Hands)) return false;
    // Step onto the roof first, then try the two sides of a hatch.
    struct Step { float back, side = 0; };
    constexpr Step steps[] = {{190},{228},{260},{135},{340},{420},{85},{480},{308},{382},{157},{45},
                              {-130,340},{-200,340},{-130,-340},{-200,-340}};
    for (auto step : steps) {
        Point q = g.at-g.n*step.back+right(g.n)*step.side;
        if (w.floor_y) {
            const float y=w.floor_y(q,450);
            if (std::fabs(y-q.y)<451) q.y=y;
        }
        if (!w.floor(q) || !fits(w,q)) {
            Contact lip;
            if (!w.probe || !w.probe(q+lift(365),q-lift(285),lip) ||
                lip.n.y<.58f || !w.floor(lip.at)) continue;
            q = lip.at;
        }
        if (!fits(w,q) || std::fabs(q.y-g.at.y)>(step.side ? 112 : 450)) continue;
        Point above;
        if (!over_lip(w,g.at,g.n,q,above)) continue;
        exit = q;
        return true;
    }
    return false;
}

// Step out backwards, then lower on the arms. The mantle clip runs
// backwards over the distance to the first hanging position.
bool take_ladder(Motion& m,const Space& w,const Tick& t) {
    if (!t.wall_moves || m.ignore || t.key.roll || t.from_rope || (t.swim && !t.key.action) ||
        (!t.key.action && !t.towards && (!t.air || !t.key.modern))) return false;
    Grip best;
    Point feet;
    float score = 1e9f;
    bool down = false;
    float sill=0;
    near_by(w.table,t.p,[&](const Hold& h,int i) {
        if (h.kind!=Ladder || h.b.y<=h.a.y || is_broken(m,i)) return;
        Point n = unit({h.nx,0,h.nz});
        const float aim = dot(t.face,n);
        const bool reverse = !t.air && t.key.action && (h.flags&Top) &&
            std::fabs(t.p.y-h.b.y)<455 && (aim>.55f || (aim<-.55f && t.key.up<0));
        if (!reverse && aim>-(t.key.action ? .5f : .75f)) return;
        if (t.swim && h.a.y>t.p.y+300) return;
        Point at = reverse ? h.b : rung_at(h,t.p.y+t.hand);
        const Point approach = reverse ? h.b : rung_at(h,t.p.y);
        const float off = std::fabs(dot(t.p-approach,right(n))), d = dot(t.p-approach,n);
        const bool wing = reverse && d>=70 && d<245 && off<410 && off>190;
        if ((!wing && off>(t.key.action ? lateral : 116)) || off+std::fabs(d-126)>=score) return;
        Point next;
        if (reverse) {
            if (d < -485 || (!wing && d > 60) || (h.flags&Hands)) return;
            Point above;
            if (!over_lip(w,at,n,t.p,above)) return;
            float hand=t.hand;
            if (w.floor_y) {
                const float floor=w.floor_y(at+n*154,0);
                const float sea_level=tide::sea(at.x,at.z);
                const float low=floor < sea_level-60 && h.b.y>sea_level ? sea_level : floor;
                if (at.y-low>180) hand=(std::min)(hand,at.y-low);
            }
            if (!ladder_space(w,above,at,n,hand,next,h)) {
                bool grip=hand<t.hand && ladder_space(w,above,at,n,t.hand,next,h);
                for (float gap : {220.f,285.f,340.f,404.f}) {
                    if (grip) break;
                    Point edge=above+n*(gap-dot(above-at,n));
                    if (!fits(w,edge) || !clear(w,above+lift(100),edge+lift(100))) continue;
                    if (ladder_space(w,edge,at,n,hand,next,h)) { grip=true; break; }
                }
                if (!grip) return;
            }
            sill=above.y;
        } else {
            const bool rising=t.air && m.jump && t.fall<0;
            // Move the hands before a post can steer a walking body aside.
            const float approach_limit=t.key.action ? 308.f : rising ? 275.f : 235.f;
            if (d<50 || d>approach_limit || at.y-t.p.y>t.hand+vertical || at.y-t.p.y<190 ||
                (t.air && !rising && at.y-t.p.y<t.hand-vertical)) return;
            if (t.air && !t.key.action && !rising && (t.fall>30 || t.speed<5)) return;
            bool found = false;
            for (float rise : {0.f,12.f,36.f,70.f,110.f}) {
                if (rise && t.air) break;
                Point q = rung_at(h,t.p.y+t.hand+rise);
                if (ladder_space(w,t.p,q,n,(std::min)(t.hand,q.y-t.p.y-rise),next,h)) { at=q; found=true; break; }
            }
            if (!found) return;
        }
        score = off+std::fabs(d-126);
        best = {h,at,n,i}; feet=next; down=reverse;
    });
    if (best.h.kind!=Ladder) return false;
    m.grip=best; m.face=best.n*-1; m.move=Clinging; m.age=m.grace=m.jump=0;
    m.high=m.slid=false; m.ring=(best.h.flags&Sound)!=0;
    m.p=down ? t.p : feet;
    m.walking=!t.key.action && !t.key.modern;
    m.lowering=down; m.descent=t.p; m.sill_y=sill; m.exit=feet; m.speed=0;
    m.ladder_hand=best.at.y-feet.y;
    return true;
}

float lower_phase(const Motion& m) {
    return limit(float(m.age)/24,0,1);
}
}
