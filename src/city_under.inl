// Part of city_rooms.cpp. Called under the room lock. The camera rides with her while her
// map position stays at the departure door. Only the final footfall changes the town.
namespace {
void open_line() {
    auto& line = g.line_;
    for (int& i : line.rooms) i = -1;
    for (size_t i = 0; i < g.room.size(); ++i) {
        Room& r = g.room[i];
        if (r.house && r.stop >= 0) line.rooms[r.stop] = int(i);
    }
    for (int i = 0; i < under::Old; ++i) if (line.rooms[i] < 0) return;
    line.live = true;
}

bool step_line(uint8_t* item) {
    auto& l = g.line_;
    if (!l.live) return false;
    l.rate = g.scene.rate;
    const bool on_stair = l.stair >= 0;
    if (on_stair) { const int to = l.goal().room; l.ready = to < 0 || l.rooms[to] < 0 || arrived(l.rooms[to]); }
    static int walked = 0;
    walked = on_stair ? walked + 1 : 0;
    if (!on_stair) l.held = 0;
    l.step(g.here < 0 ? -1 : g.room[size_t(g.here)].stop, g.scene.hour);
    if (l.message) {
        tell(say(l.message), 4);
        l.message = nullptr;
    }
    if (l.noise) {
        float origin[] = {g.scene.px, kY0 - g.level + 430, g.scene.pz};
        if (l.busy()) {
            float from[3], look[3];
            under::eyes(l, from, look);
            const V3 p = outside(*g.room[size_t(l.rooms[l.riding() ? under::Car : under::Stair])].house, {from[0], from[1], from[2]});
            origin[0] = p.x; origin[1] = p.y; origin[2] = p.z;
        }
        citysound::play(l.noise, origin, l.stair < 0 ? .88f : .17f);
        l.noise = nullptr;
    }
    if (l.move.room < 0) return false;
    if (l.rooms[l.move.room]<0) { l.move.room=-1; return false; }
    if (on_stair && !arrived(l.rooms[l.move.room])) {
        // Hold the last step during the swap. On a failed load stay at the entrance.
        if (++l.held < 20*under::Hz) { l.stair=under::Whole-1; l.leaving=under::Veil-1; }
        else tell(say("kd_shut"),4);
        l.move.room=-1;
        return false;
    }
    if (on_stair) log("rooms: the stairs to %s, %.2f s", name_of(g.room[size_t(l.rooms[l.move.room])].plan->name).c_str(), walked * kTick);
    const House& h = *g.room[size_t(l.rooms[l.move.room])].house;
    const V3 p = outside(h, {l.move.x, l.move.y, l.move.z});
    const float yaw = street_yaw(h, l.move.yaw*kPi/180);
    const int16_t turn = int16_t(std::lround((yaw-g.scene.pyaw)*32768/kPi));
    at<int32_t>(item, tr1::ITEM_POS_X) = int32_t(std::lround(p.x + kX0));
    at<int32_t>(item, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - p.y));
    at<int32_t>(item, tr1::ITEM_POS_Z) = int32_t(std::lround(p.z + kZ0));
    at<int16_t>(item, tr1::ITEM_ROT_Y) = int16_t(std::lround(yaw*32768/kPi));
    at<int16_t>(item, tr1::ITEM_SPEED) = 0;
    int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    view[0] = int16_t(view[0]+turn); view[1] = int16_t(view[1]+turn);
    // The chase camera goes with her. Left behind it would cross the ground between two stations and show the town from below.
    const int32_t* const her = &at<int32_t>(item, tr1::ITEM_POS_X);
    int32_t* const eye = reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    int32_t* const aim = reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    for (int k = 0; k < 3; ++k) eye[k] = aim[k] = her[k];
    eye[1] -= 700; aim[1] -= 500;
    l.here = l.move.room;                            // dress the destination on the very first picture
    l.move.room = -1;
    g.offer = -1;
    g.offered.clear();
    g.holding = false;
    unseen_.clear();
    return true;
}

int line_view() {
    const auto& l = g.line_;
    return l.riding() ? under::Car : l.stair >= 0 ? under::Stair : l.here;
}
void dress_line(Shared& s) {
    const int at_ = line_view();
    if (at_ < 0) return;
    const int room = g.line_.rooms[at_];
    auto& state = s.state[size_t(room)];
    if (g.line_.busy()) state.lamps = 1;
    under::dress(g.line_, at_, room, state, s.extras);
}
void line_people(std::vector<Person>& out) {
    const int at_ = line_view();
    if (at_ >= 0) under::people(g.line_, at_, *g.room[size_t(g.line_.rooms[at_])].house, out);
}
bool line_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (!g.line_.busy()) return false;
    float from[3], look[3];
    under::eyes(g.line_, from, look);
    const House& h = *g.room[size_t(g.line_.rooms[line_view()])].house;
    const V3 a = outside(h, {from[0], from[1], from[2]}), b = outside(h, {look[0], look[1], look[2]});
    *x = int(std::lround(a.x+kX0)); *y = int(std::lround(kY0-a.y)); *z = int(std::lround(a.z+kZ0));
    *tx = int(std::lround(b.x+kX0)); *ty = int(std::lround(kY0-b.y)); *tz = int(std::lround(b.z+kZ0));
    unseen_.camera(true);
    return true;
}
// The motor over the car, for as long as she is under way in it.
void lift_sound(citymix::Scene& s, const citymix::Bank& bank) {
    const Ride& w = g.ride;
    const float gain = w.from < 0 || w.there ? 0.f : under::clamp((w.t - .4f) / .3f);
    if (gain < .001f || s.count >= citymix::kPlays) return;
    const int i = bank.find("lift_run2");
    if (i < 0) return;
    const auto& group = bank.groups()[size_t(i)];
    auto& q = s.play[s.count++];
    q = citymix::Play();
    q.clip = uint16_t(group.first); q.bus = citymix::Things; q.flags = citymix::Loop; q.key = 0x7D000003u;
    q.gain = gain * group.level; q.pitch = 1; q.cut = 6000.f; q.side = 0; q.send = .2f;
}
void line_sound(citymix::Scene& s, const citymix::Bank& bank) {
    const auto& l = g.line_;
    if (!l.platform() && !l.busy() && l.here != under::Lost) return;
    for (int i = 0; i < s.count; ++i) if (s.play[i].bus == citymix::Beds || s.play[i].bus == citymix::Road) s.play[i].gain *= .025f;
    const float t = l.time(), roll = l.riding() ? l.speed() : under::clamp(t/3)*under::clamp((8-t)/4)+under::clamp((t-28)/4)*under::clamp((38-t)/6);
    const bool train = l.riding() || (l.platform() && !l.night && l.stair < 0);
    s.wind.body = train ? .13f*roll : .004f;
    s.wind.howl = 0;
    if (!train) return;
    const auto loop = [&](const char* name, int key, float gain, float pitch) {
        if (gain < .001f || s.count >= citymix::kPlays) return;
        const int i = bank.find(name);
        if (i < 0) return;
        const auto& group = bank.groups()[size_t(i)];
        auto& q = s.play[s.count++];
        q = citymix::Play();
        q.clip = uint16_t(group.first); q.bus = citymix::Things; q.flags = citymix::Loop; q.key = 0x7D000000u+key;
        q.gain = gain*group.level; q.pitch = pitch; q.cut = l.riding() ? 3600.f : 8800.f;
        q.side = l.riding() ? .08f : .66f*std::sin(std::atan2(l.offset()-g.lara.x, -11-g.lara.z)-g.yaw);
        q.send = .46f;
    };
    loop("train_run", 1, roll*.79f, .51f+roll*.47f);
    loop("train_idle", 2, l.riding() || t < 34 ? .53f : 0, .82f);
}
}
