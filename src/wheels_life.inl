// JOY wheels. A passer-by catches the eye of the porter going round
// with the parcels, follows the man on the hoist or watches the barrow.
#ifdef WITH_RIDES
struct Onlooker {
    const char* name;
    int row = -1, slot = -1;
    uint32_t who = 0, until = 0, again = 0;
    toys::P mark = {}, at = {};
    float arm = 0;
    bool spin = false, barrow = false;
};
Onlooker audience[] = {{"barrow_turn"}, {"st_parcelturn"}, {"old_stone_lift"}, {"old_hops"}};
void find_work() {
    toys::Table table;
    for (auto& a : audience) a = {a.name};
    if (!table.bind(section)) return;
    for (auto& a : audience) {
        for (size_t i = 0; i < table.count; ++i) {
            const auto& m = table.row[i];
            if (std::strcmp(a.name,m.name)) continue;
            a.row = int(i);
            const auto* p = table.point[m.first].p;
            a.mark = {p[0],p[1],p[2]};
            a.spin = m.kind == toys::SPIN;
            a.barrow = !std::strcmp(a.name,"barrow_turn");
            if (a.spin) {
                const auto* q = table.point[m.first+1].p;
                a.arm = .65f*hypotf(p[0]-q[0],p[2]-q[2]);
            }
            break;
        }
    }
}
void watch_work(float x, float z) {
    constexpr float M = traffic::kMetre;
    for (auto& a : audience) {
        float angle = 0;
        toys::P pos;
        if (a.row < 0 || fabsf(a.mark.x-x) > 25*M || fabsf(a.mark.z-z) > 25*M ||
            !toys::deck(a.row,pos,angle)) { a.slot = -1; continue; }
        a.at = a.spin ? a.mark : pos;
        a.at.x += a.arm*sinf(angle);
        a.at.z += a.arm*cosf(angle);
        a.at.y += a.barrow ? 140 : 555;
        if (a.slot >= 0 && t.steps < a.until) continue;
        a.slot = -1;
        if (t.steps < a.again || t.steps % 12 || (!a.spin && pos.y < a.mark.y+140)) continue;
        int slots[48];
        const int n = t.folk.near_walkers(a.mark.x,a.mark.z,7*M,slots,48);
        float best = 0;
        for (int i = 0; i < n; ++i) {
            const auto& w = t.folk[slots[i]];
            if (w.hid || w.speaker >= 0 || w.glances || w.visit || w.react != 0xff ||
                (w.doing != walkers::Stand && w.doing != walkers::Walk)) continue;
            const auto& p = w.now;
            if (t.net.lies(p.x,p.z) & 8) continue;
            const float dx = a.at.x-p.x, dz = a.at.z-p.z, d = hypotf(dx,dz);
            if (d < 1.6f*M || fabsf(a.at.y-p.y-600) > d) continue;
            const float facing = (sinf(p.yaw)*dx + cosf(p.yaw)*dz)/d;
            const float score = facing + (w.doing == walkers::Stand ? .4f : 0) +
                                ((w.extra & walkers::Child) && a.barrow ? .5f : 0);
            if (facing < .48f || score <= best) continue;
            const float from[] = {p.x,p.y+610,p.z}, to[] = {a.at.x,a.at.y,a.at.z};
            if (cityphys::ray(from,to,cityphys::SEE_FIXED).hit) continue;
            best = score;
            a.slot = slots[i]; a.who = w.id;
        }
        if (a.slot >= 0) {
            a.until = t.steps + 68;
            a.again = a.until + 120 + a.who%90;
        }
    }
}
void answer_work(int slot, const walkers::Walker& w, PersonState& p) {
    for (auto& a : audience) if (a.slot == slot && w.id == a.who) {
        if (w.glances || w.speaker >= 0 || (w.doing != walkers::Stand && w.doing != walkers::Walk) ||
            (t.net.lies(w.now.x,w.now.z) & 8)) { a.slot = -1; return; }
        const float dx = a.at.x-w.now.x, dz = a.at.z-w.now.z;
        if (dx*sinf(w.now.yaw)+dz*cosf(w.now.yaw) < 0) { a.slot = -1; return; }
        if (p.flags & (PersonLooks | PersonSpeaks)) return;
        p.look[0] = a.at.x; p.look[1] = a.at.y; p.look[2] = a.at.z;
        p.flags |= PersonLooks;
        if (t.steps+55 < a.until) return;
        p.mien = a.barrow ? MienJoy : MienPolite;
        p.felt = 185;
        if (w.doing == walkers::Stand && (p.act == ActWait || p.act == ActStand) &&
            !(w.extra & (walkers::Bag | walkers::Umbrella)) && !(p.flags & ~PersonLooks)) {
            if (a.barrow) p.act = w.extra & walkers::Child ? ActPoint : ActLaughLow;
            else p.act = a.spin ? ActShyWave : ActNod;
        }
        return;
    }
}
#endif

