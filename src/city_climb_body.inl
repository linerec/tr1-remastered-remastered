// JOY climb. Keep the original controller as the only way to choose a hold.
namespace {
std::atomic<bool> weighted{true};

bool supported(const Motion& m) {
    return m.move == Wall || ((m.move == Hang || m.move == Clinging) && m.grip.h.kind != Rope);
}

bool ready_to_leap(const Motion& m,const Tick& t) {
    const bool grace = m.caught && !t.key.roll && t.key.up >= 0;
    if (!supported(m) || (t.key.modern ? t.key.roll : !t.key.action && !grace)) return false;
    if (m.move != Wall) {
        if ((m.grip.h.flags & Loose) && m.age+1 >= 18) return false;
        return t.key.jump || (m.caught && m.age >= 3 && m.jump);
    }
    const auto& e = m.effort;
    if (!t.key.jump && !(t.key.dash && e.recover <= 1 && (t.key.up > 0 || t.key.side))) return false;
    if (t.key.jump && t.key.up < 0) return true;
    return !e.spent && !e.round && !e.lunge && !e.slide && !e.edge && e.strength >= .15f;
}

// Ask the controller about a jump from here. No state, stamina or marks are
// borrowed from this rehearsal. A new obstacle can still veto a real catch.
bool ahead(const Motion& m,const Space& w,Tick t,Point& aim) {
    Motion trial = m;
    trial.age = (std::max)(3,m.age);
    t.key.jump = t.key.action = true;
    t.key.roll = false;
    if (m.move == Wall) trial.climb_wall(w,t,true);
    else trial.control(w,t);
    t.key.jump = t.key.dash = false;
    if (trial.move == Wall) {
        if (!trial.effort.lunge) return false;
        while (trial.move == Wall && trial.effort.lunge) trial.climb_wall(w,t,true);
        if (trial.move == Wall) {
            const Plants& pins = trial.effort.plants;
            const int i = t.key.side < 0 ? 0 : 1;
            if (trial.effort.spent || !(pins.fixed & (1u<<i))) return false;
            aim = pins.point[i];
            return true;
        }
    } else if (trial.launch) {
        t.air = true; t.run = t.towards = t.from_rope = false;
        t.face = trial.face; t.speed = trial.speed; t.fall = trial.fall;
        t.p = trial.p;
        for (int j = 0; j < 30 && !trial.held(); ++j) {
            const Point was = t.p;
            t.fall += 6;
            t.p = was+t.face*t.speed-lift(t.fall);
            if (!fits(w,t.p) || !clear(w,was+lift(390),t.p+lift(390))) return false;
            trial.control(w,t);
        }
    }
    if (!trial.held() || trial.move == Pull || trial.move == Spring || same(trial.grip.h,m.grip.h)) return false;
    aim = trial.grip.at;
    return true;
}

void look(Motion& m,const Space& w,const Tick& t,float strength) {
    Load& b = m.load;
    const auto& e = m.effort;
    const auto& k = t.key;
    const int hand = k.side < 0 ? 0 : 1;
    Point aim;
    bool show = false;
    if (supported(m) && !m.turning && !b.gather && !e.lunge && !e.round && !e.edge &&
        !e.slide && !e.spent && (std::min)(strength,e.strength) >= .2f && (k.side || k.up) &&
        ((e.plants.fixed|e.plants.support)&(1u<<(1-hand))) &&
        (m.move == Wall || w.table.count || w.table.extra) && ahead(m,w,t,aim)) {
        const Point d = aim-m.grip.at;
        show = (!k.side || dot(d,right(m.face))*k.side > 24) && (!k.up || d.y*k.up > 24);
    }
    if (show && (b.hand == hand || !b.reach)) {
        b.aim = aim;
        b.hand = hand;
        b.reach = (std::min)(1.f,b.reach+.34f);
    } else {
        b.reach = (std::max)(0.f,b.reach-(show || b.gather ? .5f : .18f));
        if (!b.reach) b.hand = -1;
    }
}

// Check each sole separately. A lip can overhang empty air on just one side.
void soles(Motion& m,const Space& w) {
    auto& b = m.load;
    b.planted = 0;
    if (m.move == Swing) return;
    const Plants& p = m.effort.plants;
    for (int i = 0; i < 2; ++i) {
        const unsigned bit = 4u<<i;
        const Point from = p.hips+right(m.face)*(i ? 70.f : -70.f)-lift(i ? 302.f : 322.f);
        Contact q;
        if (wall_hit(w,from-m.face*40,from+m.face*245,q) && dot(q.n,m.face) < -.65f) {
            b.boots[i] = q.at+q.n*(std::max)(0.f,q.relief);
            b.planted |= bit;
        }
        if (m.move == Wall && ((p.fixed|p.support)&bit)) {
            b.boots[i] = p.point[2+i];
            b.planted |= bit;
        }
    }
}

void absorb(Motion& m,const Tick& t,float arrival) {
    Load& b = m.load;
    if (arrival > 0) {
        b.impact = limit((arrival-16)/126,0,1);
        b.catch_left = b.impact > 0 ? 8 : 0;
        b.sink = 0;
        b.velocity = 0;
    }
    if (!b.catch_left) return;
    const bool interrupt = arrival == 0 && (t.key.up || t.key.side || t.key.jump);
    if (interrupt) b.catch_left = (std::min)(b.catch_left,3);
    // Critical damping, double pole at 1/2. Impulse comes from approach
    // speed. Never cross the unloaded position on the way back.
    b.velocity = (b.velocity-b.sink)*.25f+44*b.impact;
    b.impact *= .4f;
    if (interrupt) b.velocity = (std::min)(b.velocity,-b.sink*.55f);
    b.sink = (std::max)(0.f,b.sink+b.velocity);
    --b.catch_left;
}
}

bool body_enabled() { return weighted.load(); }
void enable_body(bool on_) { weighted = on_; }

void Motion::step(const Space& w,const Tick& t) {
    struct FitOnExit { // JOY climb
        Motion& m;
        const Space& space;
        ~FitOnExit() { m.fit(space); }
    } fit_after{*this,w};
    auto& b = load;
    if (!body_enabled() || t.hook || t.from_rope) {
        b = {};
        control(w,t);
        return;
    }
    const Move before = move;
    const float strength = effort.strength;
    const int flight = effort.lunge;
    Tick input = t;
    if (!b.gather && ready_to_leap(*this,t)) {
        b.duration = b.chain > 0 ? 3 : 5;
        b.gather = b.duration+1;
        b.side = b.up = 0;
        b.catch_left = 0;
        b.velocity = 0;
        soles(*this,w);
    }
    if (b.chain) --b.chain;
    if (b.gather) {
        // A second press shares the committed takeoff. Follow the last
        // non-neutral direction, including a correction on release.
        if (t.key.side || t.key.up) { b.side = t.key.side; b.up = t.key.up; }
        if (--b.gather > 0) {
            launch = stand = tug = ring = effort.sound = false;
            side = up = jump = 0;
            const float drive = move == Wall && b.up >= 0 ? lunge_length*1.5f/flight_ticks :
                b.up > 0 ? rise_up : std::hypot(push_out,rise_back);
            const float rate = b.duration == 3 ? .69f : .52f;
            // With the hands already overhead less of the load can go down.
            const float goal = limit(drive*.55f+speed*.14f,34,58)*(move == Wall ? 1.f : .61f);
            b.velocity = (1-rate)*(1-rate)*b.velocity+rate*rate*(goal-b.sink);
            b.sink += b.velocity;
            look(*this,w,t,strength);
            return;
        }
        input.key.action = input.key.jump = true;
        input.key.roll = false;
        input.key.side = b.side; input.key.up = b.up;
        if (move != Wall) age = (std::max)(age,3);
        b.sink = b.velocity = 0;
    }
    control(w,input);
    if (move == Wall && effort.lunge) {
        if (!flight) { b.chain = 15; b.peak = 0; }
        b.peak = (std::max)(b.peak,speed);
        b.reach = 0; b.hand = -1;
        return;
    }
    if (!supported(*this) && move != Swing) {
        const int left = launch && fall < 0 && (before == Wall || before == Hang || before == Clinging) ? 15 : b.chain;
        b = {};
        if (move == Free && (t.air || launch)) b.chain = left;
        return;
    }
    float arrival = 0;
    if (before == Free && t.air) arrival = std::hypot(t.fall,t.speed);
    if (before == Wall && flight == 1 && !effort.spent) arrival = b.peak;
    if (!b.catch_left) b.sink = b.velocity = 0;
    if (arrival > 0 || move == Hang || move == Clinging) soles(*this,w);
    absorb(*this,t,arrival);
    look(*this,w,t,strength);
}
