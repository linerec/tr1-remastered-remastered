// Extra destinations for talks outside the errand journal. Resolve names just once, on script load.
namespace destinations {
struct Place { size_t talk; int zone, car, npc; };
std::vector<Place> places;
void read(const Script& s) {
    places.clear();
    for (size_t i = 0; i < s.talks.size(); ++i) {
        const Talk& t = s.talks[i];
        if (t.mark.empty() || t.level > 0) continue;
        bool step = false;
        for (const auto& e : s.errands) for (const auto* a : {&e.steps,&e.other})
            if (std::find(a->begin(),a->end(),t.id) != a->end()) step = true;
        if (!step) places.push_back({i,s.zone_index(t.mark),s.car_index(t.mark),s.npc_index(t.mark)});
    }
}
void add(objectives::Page& page, const GameWorld& w) {
    using namespace objectives;
    shen_news::played.store(quest_flag("dagger_play"),std::memory_order_relaxed);
    for (const auto& place : places) {
        if (page.count >= capacity) return;
        const Talk& t = g_script.talks[place.talk];
        if (((t.once || t.on == Trigger::kAuto) && w.seen(t.id)) || !holds(t.when,w)) continue;
        Pin p;
        p.goal = Goal::Errand;                          // map only, never visible above her head
        const int k = place.npc;
        if (place.zone >= 0) {
            const auto& z = g_script.zones[place.zone];
            p.x = int((z.x0+z.x1)*kBlock*.5); p.z = int((z.z0+z.z1)*kBlock*.5);
            p.y = (z.pin ? z.pin : guests::height_at(p.x/kBlock,p.z/kBlock))-540;
        } else if (place.car >= 0) {
            street::Pose q{};
            if (!stock::where(size_t(place.car),q)) continue;
            p.x = int(q.x); p.z = int(q.z); p.y = int(q.y)-900;
        } else if (k >= 0 && size_t(k) < g_npc.size()) {
            street::Pose q{};
            if (!folk::pose(size_t(k),q)) {
                if (g_npc[k].item < 0 || grounded_npc(g_npc[k].item)) continue;
                q = street_pose(item_at(g_npc[k].item));
            }
            p.x = int(q.x); p.z = int(q.z); p.y = int(q.y)-900;
        } else continue;
        bool duplicate = false;
        for (int i = 0; i < page.count; ++i) {
            const auto& a = page.pins[i];
            if (a.goal == p.goal && a.x == p.x && a.z == p.z && a.y == p.y) duplicate = true;
        }
        if (duplicate) continue;
        if (!t.prompt.empty()) set_wstr(p.name,40,t.prompt);
        else if (k >= 0) set_wstr(p.name,40,g_script.npcs[k].name);
        else set_wstr(p.name,40,g_script.ui_examine);
        page.pins[page.count++] = p;
    }
}
} // namespace destinations

// No second camera. The light on the listener's side is the lamp behind the screen.
// The first wing crosses his face twice, then the shadow of the man goes down the steps.
void last_act(city::GuestLamp& lamp, double share) {
    if (!g_scene.on || g_scene.talk < 0 || g_scene.line < 2 || g_script.talks[g_scene.talk].id != "shen_answer") return;
    const auto now = GetTickCount64();
    const float seconds = now > g_ui.line_ms ? float(now-g_ui.line_ms)*.001f : 0;
    const bool down = g_scene.line >= 5;
    const float pass = .5f+.5f*std::cos((down ? 6.f : 3.6f)*seconds);
    const float open = g_scene.line > 5 ? 1.f : down ? (std::min)(1.f,seconds*.22f) : 0.f;
    const float power = float(share)*(.06f+.57f*(open+(1.f-open)*pass));
    const float x = lamp.face[0]+(lamp.at[0]-lamp.face[0])*.41f;
    const float z = lamp.face[2]+(lamp.at[2]-lamp.face[2])*.41f;
    shen_light::play({{x+180*1024,2560-lamp.face[1]-105.f-open*150.f,z-488*1024,960.f},
                      {power,1.f,1.f,0.f}},now);
    lamp.power *= .4f;
}
