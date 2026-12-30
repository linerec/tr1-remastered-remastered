// Front seats. Keep the person and the shoulder strap on the same
// interpolated pair of poses. The helmet and the blue light are outside
// the normal roof allowance. A small van has a high box but a low cab.
// Centre of the wheel and its distance ahead of the cushion. From
// carbody.inside, which mounts it 330 mm behind the dash.
void footwell(PersonState& o, const char* kind, float up, float seat, bool driver) {
    struct Rim { const char* name; float y, z; };
    static const Rim wheels[] = {
        {"hatch80",410,91}, {"hatch90",423,130}, {"city",410,104}, {"saloon",419,109},
        {"police",419,109}, {"executive",430,122}, {"estate",417,109}, {"people",462,104},
        {"coupe",397,169}, {"van_small",414,91}, {"taxi",480,87}, {"van_large",527,212},
        {"minibus",527,212}, {"ambulance",527,212}, {"milk_float",475,122}
    };
    o.motion[3] = -8.f;
    o.motion[0] = -(seat - 108.f + 46.f - up);
    if (!driver) return;
    o.motion[1] = seat + 198.f - up;
    o.motion[2] = 175.f;
    for (const Rim& wheel : wheels) if (!std::strcmp(kind, wheel.name)) {
        o.motion[1] = wheel.y - up;
        o.motion[2] = wheel.z;
        break;
    }
}

void show_drivers(float ex, float ez) {
    for (auto& car : made.cars) {
        if (car.slot < 0 || made.folk.size() >= kPeople) continue;
        const auto& v = t.cars[car.slot];
        if (v.doing == traffic::Parked || t.cars.troubled(car.slot) || t.cars.there(car.slot, v.id)) continue;
        char kind[24];
        car_kind(car.model, kind, sizeof kind);
        const CarSeat* s = car_seat(kind);
        if (!s) continue;
        const bool high = v.kind == traffic::BusK || v.kind == traffic::Coach || v.kind == traffic::Lorry || v.kind == traffic::FireEngine ||
                          v.kind == traffic::Tractor || v.kind == traffic::MilkFloat;
        const bool police = v.kind == traffic::Police;
        const bool small = !std::strcmp(kind, "van_small");
        const bool light = v.kind <= traffic::Van || police || v.kind == traffic::Ambulance || v.kind == traffic::Wrecker || v.kind == traffic::Lorry;
        const float roof = police ? 598.f : small ? 610.f : s->tall;
        const float distance = std::hypot(v.now.x - ex, v.now.z - ez);
        const bool together = police || (v.kind <= traffic::EstateCar && (v.seed >> 11) % 4 == 0) ||
                              (v.kind == traffic::Van && (v.seed >> 13) % 6 == 0);
        for (int j = 0; j <= int(together) && made.folk.size() < kPeople; ++j) {
            const uint32_t seed = j ? traffic::mix(v.seed ^ 1531u) : v.seed;
            const char* who = police ? "police" : v.kind == traffic::Ambulance ? "ambulance" : high ? "officeman" : seed & 1 ? "man" : "woman";
            const unsigned look = people_look(who, seed);
            const float tall = people_height(look) * 434.f;
            const float top = roof - (police ? 112.f : 46.f) - 195.f - .56f * tall;
            const float cushion = s->up - 195.f + (v.kind == traffic::Lorry || v.kind == traffic::Wrecker ? 55.f : 0.f);
            const float up = (std::min)(cushion, top);
            const float right = j ? -s->right : s->right;
            Person p = {};
            const auto put = [&](PersonState& o, const traffic::Pose& at) {
                const float sn = std::sin(at.yaw), cs = std::cos(at.yaw), sp = std::sin(at.pitch), cp = std::cos(at.pitch);
                const float ahead = s->ahead - car.mid;
                o.p[0] = at.x + cs * right + sn * (cp * ahead - sp * up);
                o.p[1] = at.y + sp * ahead + cp * up;
                o.p[2] = at.z - sn * right + cs * (cp * ahead - sp * up);
                o.yaw = at.yaw;
                o.act = uint8_t(j ? ActChairStill : ActKeys);
                o.since = 9.f + float(seed % 90);
            };
            put(p.was, v.was);
            put(p.now, v.now);
            if (light || v.kind == traffic::MilkFloat) {
                footwell(p.now, kind, up, s->up, !j);
                std::memcpy(p.was.motion, p.now.motion, sizeof p.now.motion);
            }
            p.before = p.now.act;
            p.look = uint16_t(look);
            if (light && distance < 22 * 1024.f) car.belt[j] = uint16_t(made.folk.size() + 1);
            made.folk.push_back(p);
        }
    }
}

void seat_belts(std::vector<Moving>& out, const CarShown& car, const std::vector<Person>& folk, float f, float yaw) {
    if (!car.belt[0]) return;
    static const int mesh[] = {prop("car_belt_right"), prop("car_belt_left")};
    for (int j = 0; j < 2; ++j) {
        if (!car.belt[j] || car.belt[j] > folk.size() || mesh[j] < 0) continue;
        const auto& person = folk[car.belt[j] - 1];
        Moving m = {};
        for (int i = 0; i < 3; ++i) m.p[i] = person.was.p[i] + (person.now.p[i] - person.was.p[i]) * f;
        m.mesh = uint32_t(mesh[j]);
        m.scale = 1.f;
        m.q[1] = std::sin((yaw + kPi) * .5f);
        m.q[3] = std::cos((yaw + kPi) * .5f);
        m.tint = 0xFFFFFFFFu;
        out.push_back(m);
    }
}
