// A first glint after a few paces, then one invitation at a time.
struct Next { int id = -1, since = 0, due = 80; Kind previous = Kinds; V3 from; } next;
void discover() { next = {}; }
void choose(V3 p) {
    int best = -1;
    float score = sq(61*M);
    const float sx = std::sin(g.her.yaw), sz = std::cos(g.her.yaw);
    town.around(p,60*M,[&](int i, const Place& q) {
        if ((q.kind==Laundry && !out_to_dry(q)) || q.had || q.kind == next.previous || q.kind == Sash || q.kind == Garden || q.kind == Seat ||
            (q.kind == Pool && g.her.wet < .23f) || q.kind == Stone || q.kind == Pipe || q.kind == Gutter) return;
        const V3 d = q.p-p;
        float r = dot(d,d);
        if (r > sq(60*M) || r < sq(2.4f*M)) return;
        if ((front(q) || q.kind == Awning) && d.x*q.s-d.z*q.c > 0) return;
        float priority = q.kind == Brass || q.kind == Keys || q.kind == Jet || q.kind == Find || q.kind == Walter ? .22f :
            q.kind == Door || q.kind == Rail || q.kind == Lamp ? 1.f : .59f;
        const float w = priority*r*(.68f-.31f*(sx*d.x+sz*d.z)/std::sqrt(r));
        if (w < score) { best = i; score = w; }
    });
    if (best < 0) return;
    auto& q = town.all[best];
    q.had = true;
    next = {best,g.tick,g.tick+250,q.kind,p};
    sound(q.kind == Jet || q.kind == Pool ? "drip" : q.kind == Keys ? "piano_19" :
          q.kind == Shop || q.kind == Bell || q.kind == Rope ? "bell_cycle" : q.kind == Door ? "door" :
          q.kind == Pot || q.kind == Find ? "pigeon_wood" : "robin",q.p,.38f);
}
void call_step() {
    if (g.her.busy) return;
    if (g.tick >= next.due && g.tick >= g.until && g.tick-g.visit.last > 160 && (accident.which < 0 || g.tick-accident.since > 220) &&
        (span(g.her.p-next.from)>sq(3*M) || g.tick-next.due > 360)) {
        next.due = g.tick+95;
        calls(g.her.p.x,g.her.p.y,g.her.p.z);
    }
    int age = g.tick-next.since;
    if (next.id < 0 || age > 68) return;
    const Place& q = town.all[next.id];
    const float t = float(age)/68;
    if (q.kind == Pool || q.kind == Jet) spray(q.p,age,1);
    else if (front(q)) {
        // A brass ring stirs on the door.
        float swing=.45f*std::sin(16*t)*std::sin(pi*t);
        block(q,202,746,13,33,38,78,0x553723);
        put(HANDBELL,q.at(202,746,52),face(q)*rz(swing)*scale(.54f)*kit::move({0,-202,0}),0xFFFFFF,.23f);
    } else flight(q.at(0,330,0),q.at(920,330,580),t,5,false);
}
