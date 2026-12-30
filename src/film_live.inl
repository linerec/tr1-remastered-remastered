// Lara in a film whose set is the live level (`set home`, film_play.h): the game's own Lara, with her clothes, hair, face and lips, stands
// on the film's marks and plays its clips. Included once in quest.cpp, behind home_motion.inl. Control thread.
namespace film_live {
struct Before { bool on = false; int item = 0; int32_t pos[3]; int16_t rot[3], room, anim, frame, state, goal, speed, fall; uint16_t flags; };
Before before{};
int begun = -1;
std::map<std::string, poses::Clip> clips;               // models\clips_lara.fmd, in the game's own frames
bool looked = false;

// Clips written for the films hang their bones as they like; here they become frames of her fifteen pieces, thirty a second.
void load_clips() {
    if (looked) return;
    looked = true;
    filmmodel::Model rig;
    filmgame::Moves moves;
    size_t row = 0;
    if (!moves.load(std::wstring(module_dir()) + L"\\DATA\\GYM.PDP") || !filmgame::skeleton(moves, 0, rig, row) || rig.bone.size() != 16) return;
    const int n = filmgame::borrow(filmstage::folder() + L"\\models\\clips_lara.fmd", rig);
    std::vector<filmmodel::Row> pose;
    for (int c = 0; c < n; ++c) {
        const auto& q = rig.clip[size_t(c)];
        poses::Clip out;
        out.loop = q.loop != 0;
        const int frames = (std::max)(1, int(float(q.frames) / q.fps * 30.f + .5f));
        for (int f = 0; f < frames; ++f) {
            rig.pose(c, float(f) / 30.f, 0, pose);
            street::Frame k{};
            k.n = 15;
            for (int i = 0; i < 3; ++i) k.root[i] = int16_t(std::lround(pose[1].p[i] * (i == 1 ? -434.f : 434.f)));
            for (int j = 0; j < 15; ++j) {
                filmmodel::Row r = pose[size_t(j) + 1];
                r.q[0] = -r.q[0]; r.q[2] = -r.q[2];                    // the game's y goes down
                const auto m = filmmodel::matrix(r).m;
                k.rot[j] = street::encode({{m[0][0], m[1][0], m[2][0]}, {m[0][1], m[1][1], m[2][1]}, {m[0][2], m[1][2], m[2][2]}});
            }
            out.frames.push_back(k);
        }
        clips[q.name] = out;
    }
    log("film: %d clips of hers", n);
}
const poses::Clip* clip_of(const std::string& name) {
    const auto i = clips.find(name);
    return i != clips.end() ? &i->second : poses::bank().find(0, name.c_str());
}
void keep(uint8_t* it) {
    before.on = true;
    memcpy(before.pos, it + tr1::ITEM_POS_X, 12); memcpy(before.rot, it + tr1::ITEM_ROT_X, 6);
    before.room = at<int16_t>(it, tr1::ITEM_ROOM); before.anim = at<int16_t>(it, tr1::ITEM_ANIM); before.frame = at<int16_t>(it, tr1::ITEM_FRAME);
    before.state = at<int16_t>(it, tr1::ITEM_STATE); before.goal = at<int16_t>(it, tr1::ITEM_GOAL);
    before.speed = at<int16_t>(it, tr1::ITEM_SPEED); before.fall = at<int16_t>(it, tr1::ITEM_FALL_SPEED); before.flags = at<uint16_t>(it, tr1::ITEM_FLAGS);
}
void to_room(uint8_t* it, int16_t room) { if (room >= 0 && room != at<int16_t>(it, tr1::ITEM_ROOM)) reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(item_index(it), room); }
void give_back(uint8_t* it) {
    if (!before.on) return;
    before.on = false;
    to_room(it, before.room);
    memcpy(it + tr1::ITEM_POS_X, before.pos, 12); memcpy(it + tr1::ITEM_ROT_X, before.rot, 6);
    at<int16_t>(it, tr1::ITEM_ANIM) = before.anim; at<int16_t>(it, tr1::ITEM_FRAME) = before.frame;
    at<int16_t>(it, tr1::ITEM_STATE) = before.state; at<int16_t>(it, tr1::ITEM_GOAL) = before.goal;
    at<int16_t>(it, tr1::ITEM_SPEED) = before.speed; at<int16_t>(it, tr1::ITEM_FALL_SPEED) = before.fall; at<uint16_t>(it, tr1::ITEM_FLAGS) = before.flags;
    acting::channel().clear();
}
// Control owns all integration. Do not advance by a render frame or reset at a camera cut.
filmcontact::Book book;
filmcontact::Rest rest;
float cushion=0, sink=0;
void recline(street::Frame& f, float t) {
    using namespace street;
    posture::Joint j[posture::Pieces];
    if (!posture::pieces(f,j)) return;
    // A compliant support under hips, shoulder blades and head. The frame already has breath.
    const float gap = (std::min)({-52.f-j[0].p.y, -59.f-j[7].p.y, -55.f-(j[14].p+j[14].r*posture::kMiddle).y});
    const float dt = rest.last < 0 || t < rest.last || t-rest.last > .25f ? 0 : t-rest.last;
    if (!dt) { if (rest.last!=t) { cushion=gap; sink=0; } }
    else for (int n=0; n<8; ++n) {
        const float step=dt*.125f;
        sink+=(4257.54f-1550.f*(std::max)(0.f,cushion-gap)-55.f*sink)*step;
        cushion+=sink*step;
    }
    const int drop=int(std::lround((std::max)(-6.f,(std::min)(12.f,cushion))));
    f.root[1]=int16_t(f.root[1]+drop);
    for (auto& piece:j) piece.p.y+=float(drop);
    rest.settle(j,t,1);
    filmstudy::rest(j,1);
    for (int k:{8,11}) for (int i=k; i<k+3; ++i)
        f.rot[i]=encode((i==k ? j[7] : j[i-1]).r.inv()*j[i].r);
}
// Where her hands, head and back are in this pose, for what she holds and for the lens: metres of the film, y up.
void hands(const std::string& hers, const street::Frame& f, int x, int y, int z, float yaw, float resting) {
    using namespace street;
    posture::Joint piece[posture::Pieces];                              // as they will be seen: in this frame, and as she carries herself in it
    if (!posture::pieces(f, piece)) return;
    if (home_draw::cache().sample[home_draw::player].upright != 0) posture::with(piece);
    filmcontact::finish(piece);
    static const struct { const char* name; int piece; float at[3]; } parts[] = {{"hand_r", 10, {0, -.08f, .02f}}, {"hand_l", 13, {0, -.08f, .02f}},
        {"muzzle_r", 10, {-.026f, -.25f, .075f}}, {"muzzle_l", 13, {.024f, -.25f, .075f}},      // of the pistol in it (HAND_PISTOL)
        {"foot_l", 3, {0, -.05f, .05f}}, {"foot_r", 6, {0, -.05f, .05f}},
        {"back", 7, {0, .25f, -.12f}}, {"chest", 7, {0, .25f, .12f}}, {"head", 14, {0, .12f, 0}}, {"mouth", 14, {0, .055f, .115f}}};
    const float a = yaw * .01745329f, sn = std::sin(a), cs = std::cos(a);
    for (const auto& q : parts) {
        const V at_ = piece[q.piece].p;
        const Mat turn = piece[q.piece].r;
        const auto level = [&](V v) { return V{v.x * cs + v.z * sn, v.y, v.z * cs - v.x * sn}; };
        const V o = level(at_ + turn * V{q.at[0] * float(film_home::kMetre), -q.at[1] * float(film_home::kMetre), q.at[2] * float(film_home::kMetre)});
        const V axis[3] = {level(turn.x), level(turn.y), level(turn.z)};
        films::Pose r;
        r.p[0] = float((x + o.x - film_home::kStep[0]) / film_home::kMetre); r.p[1] = float((film_home::kStep[1] - y - o.y) / film_home::kMetre); r.p[2] = float((z + o.z - film_home::kStep[2]) / film_home::kMetre);
        for (int k = 0; k < 3; ++k) { const float up = k == 1 ? -1.f : 1.f; r.m[0][k] = axis[k].x * up; r.m[1][k] = -axis[k].y * up; r.m[2][k] = axis[k].z * up; }
        r.there = r.turned = true;
        r.yaw = std::atan2(r.m[0][2], r.m[2][2]) * 57.29578f;
        r.speed = -1;
        filmplay::stands(hers + "." + q.name, r);
        if (q.piece==posture::Head && !strcmp(q.name,"head") && resting>=0) {
            book.follow(piece[posture::Head],resting);
            const V pos=level(book.p);
            r.p[0]=float((x+pos.x-film_home::kStep[0])/film_home::kMetre);
            r.p[1]=float((film_home::kStep[1]-y-pos.y)/film_home::kMetre);
            r.p[2]=float((z+pos.z-film_home::kStep[2])/film_home::kMetre);
            const V axes[]={level(book.turn.x),level(book.turn.y),level(book.turn.z)};
            for (int k=0;k<3;++k) { r.m[0][k]=axes[k].x; r.m[1][k]=-axes[k].y; r.m[2][k]=axes[k].z; }
            filmplay::stands(hers+".support",r);
        }
    }
}
// Her fifteen joints as this pose has them, in the item's own matrices: the braid hangs from what stands there.
void joints(uint8_t* it, const street::Frame& f, float yaw) {
    using namespace street;
    static const int up[15] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7};
    const auto bones = *reinterpret_cast<int32_t**>(g_base + tr1::RVA_BONES_PTR);
    if (!bones || f.n != 15) return;
    const float a = yaw * .01745329f, sn = std::sin(a), cs = std::cos(a);
    const auto level = [&](V v) { return V{v.x * cs + v.z * sn, v.y, v.z * cs - v.x * sn}; };
    V at_[15];
    Mat turn[15];
    for (int j = 0; j < 15; ++j) {
        if (!j) { at_[0] = V{float(f.root[0]), float(f.root[1]), float(f.root[2])}; turn[0] = decode(f.rot[0]); }
        else {
            const int32_t* const b = bones + 4 * (j - 1);
            at_[j] = at_[up[j]] + turn[up[j]] * V{float(b[1]), float(b[2]), float(b[3])};
            turn[j] = turn[up[j]] * decode(f.rot[j]);
        }
        const V x = level(turn[j].x), y = level(turn[j].y), z = level(turn[j].z), p = level(at_[j]);
        const float m[12] = {x.x, y.x, z.x, p.x, x.y, y.y, z.y, p.y, x.z, y.z, z.z, p.z};
        int32_t* const o = reinterpret_cast<int32_t*>(it + tr1::ITEM_JOINT_MATRICES + size_t(j) * tr1::JOINT_STRIDE);
        for (int k = 0; k < 12; ++k) o[k] = int32_t(std::lround(m[k] * 16384.f));
    }
}
// At a cut she stands somewhere else, and her braid would fly after her: it hangs down anew, and has come to rest before anybody sees it.
void hang_braid(float yaw) {
    static const bool known = [] {
        const uint8_t a[] = {0x40, 0x55, 0x53, 0x41, 0x54}, b[] = {0xC7, 0x05};
        const bool ok = !memcmp(g_base + tr1::RVA_HAIR_CONTROL, a, sizeof a) && !memcmp(g_base + tr1::RVA_HAIR_ANEW, b, sizeof b);
        if (!ok) log("film: the braid's functions are not where they were: it swings at a cut");
        return ok;
    }();
    if (!known) return;
    reinterpret_cast<void (*)(int)>(g_base + tr1::RVA_HAIR_ANEW)(tr1::OBJ_HAIR);
    for (int i = 0; i < 41; ++i) {
        reinterpret_cast<void (*)(int, int)>(g_base + tr1::RVA_HAIR_CONTROL)(1, tr1::OBJ_HAIR);
        // Bowed deep, straight down goes through her own head, whose ball pushes the braid out on top, and there it would stand. A little to
        // her side, and it finds its way.
        if (!i) for (int k = 1; k < 7; ++k) {
            int32_t* const link = reinterpret_cast<int32_t*>(g_base + tr1::RVA_HAIR_LINKS + size_t(k) * tr1::HAIR_STRIDE);
            link[0] += int32_t(std::cos(yaw * .01745329f) * 14.f * float(k)); link[2] -= int32_t(std::sin(yaw * .01745329f) * 14.f * float(k));
        }
    }
}
int hang = 0;                                                             // ticks behind a film in which it is done again
// A film that ends in the middle of play leaves her where the player goes on (`then stand X Z YAW`), and the view behind her.
void stand_down(uint8_t* it) {
    films::Mark m;
    if (!filmplay::ends(m)) return;
    double l[3];
    film_home::to_level(m.p, l);
    const int x = int(std::lround(l[0])), y = int(std::lround(l[1])), z = int(std::lround(l[2]));
    const int r = carriedOff::room_at(x, y - 300, z);
    int16_t room = r >= 0 ? int16_t(r) : at<int16_t>(it, tr1::ITEM_ROOM);
    const int h = floor_at(x, y - 700, z, &room);
    if (h == tr1::NO_HEIGHT || std::abs(h - y) > 700) { log("film: no floor for her at %d %d %d", x, y, z); return; }
    to_room(it, room);
    at<int32_t>(it, tr1::ITEM_POS_X) = x; at<int32_t>(it, tr1::ITEM_POS_Y) = h; at<int32_t>(it, tr1::ITEM_POS_Z) = z;
    at<int16_t>(it, tr1::ITEM_ROT_Y) = yaw_of(m.yaw);
    lara_stand(it);
    int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    view[0] = view[1] = yaw_of(m.yaw);
}
// The shot's lamps in the game's own list of lights, for this tick: they fall on the house and on her (film_stage.cpp, lamps(): on what is the film's own).
void lamps(const films::Shot& s, float ms) {
    const auto spot = [&](const films::Spot& q, float* m) {
        if (!q.set) return false;
        if (q.on.empty()) { memcpy(m, q.p, 12); return true; }
        if (q.on == "lens") { const films::View v = films::camera(s, ms, [&](const std::string& who) { return filmplay::where(s, who, ms); }); for (int k = 0; k < 3; ++k) m[k] = v.eye[k] + q.p[k]; return true; }
        const films::Pose o = filmplay::where(s, q.part.empty() ? q.on : q.on + "." + q.part, ms);
        if (!o.there) return false;
        const float a = o.yaw * .01745329f, sn = std::sin(a), cs = std::cos(a);
        for (int k = 0; k < 3; ++k) m[k] = o.p[k] + (o.turned ? o.m[k][0] * q.p[0] + o.m[k][1] * q.p[1] + o.m[k][2] * q.p[2] : k == 0 ? q.p[0] * cs + q.p[2] * sn : k == 1 ? q.p[1] : q.p[2] * cs - q.p[0] * sn);
        return true;
    };
    int& count = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_DYN_COUNT);
    const auto shine = [&](const float* a, float reach, const float* rgb, float power) {
        if (count < 0 || count >= tr1::DYN_MAX) return;
        double l[3];
        film_home::to_level(a, l);
        uint8_t* const e = g_base + tr1::RVA_DYN_LIGHTS + size_t(count) * tr1::DYN_STRIDE;
        for (int k = 0; k < 3; ++k) at<int32_t>(e, tr1::DYN_X + 4 * uint32_t(k)) = int32_t(std::lround(l[k]));
        at<uint16_t>(e, tr1::DYN_FALLOFF) = uint16_t((std::min)(60000.f, (std::max)(1.f, reach * float(film_home::kMetre))));        // level units; a flame has 3328
        e[tr1::DYN_TYPE] = *(g_base + tr1::RVA_DYN_TYPE);
        e[tr1::DYN_ON] = 1;
        for (int k = 0; k < 3; ++k) e[tr1::DYN_R + uint32_t(k)] = uint8_t(films::clamp01(rgb[k] * power) * 255.f);
        ++count;
    };
    for (const films::Fx& f : s.fx) {                                      // a shot lights what is round it: for two ticks
        if (f.name != "muzzle" || ms < float(f.at) || ms >= float(f.at) + films::kFlash * 1000 || !f.p.set) continue;
        films::Spot q = f.p;
        if (q.part == "hand_r") q.part = "muzzle_r"; else if (q.part == "hand_l") q.part = "muzzle_l";
        float a[3];
        const float fire[3] = {1, .74f, .42f};
        if (spot(q, a) || spot(f.p, a)) shine(a, 7, fire, f.strength);
    }
    for (const films::Light& q : s.lights) {
        float a[3], b[3];
        if (count < 0 || count >= tr1::DYN_MAX || ms < float(q.at) || ms >= float(q.at) + float(q.length) || !spot(q.p, a)) continue;
        bool off = false;                                                 // `light off NAME at MS` further down
        for (const auto& o : s.lights) off = off || (o.name == q.name && !o.p.set && o.power <= 0 && ms >= float(o.at));
        if (off) continue;
        const float t = films::clamp01((ms - float(q.at)) / float((std::max)(1, (std::min)(q.length, s.total - q.at))));
        if (q.to.set && spot(q.to, b)) for (int k = 0; k < 3; ++k) a[k] = films::mix(a[k], b[k], t);
        const float power = (q.last >= 0 ? films::mix(q.power, q.last, t) : q.power) * (1 - q.flicker * (.5f + .5f * films::wander(ms * .0063f, float(q.name.size()) + q.p.p[0])));
        shine(a, q.reach, q.rgb, power);
    }
}
// How far something of the house is in her right hand (`hold lara right telephone at MS`, `hold lara right none at MS`): 0 not yet, 1 quite; below 0 there is no film.
// The receiver attaches at the grip cue. Its travel is in the arm solve.
float in_hand(const char* what, float lasts) {
    films::Shot s;
    float ms = 0;
    if (!filmplay::live() || !filmplay::shot(s, ms)) return -1;
    float in = 0;
    bool had = false;
    for (const films::Hold& h : s.holds) {                                // in the order of the script; one that begins with the shot has been there before it
        if (h.hand != "right" || float(h.at) > ms) continue;
        const bool takes = h.prop == what;
        if (!takes && !had) continue;
        const float t = h.at <= 0 ? 1.f : acting::ease((ms - float(h.at)) / lasts);
        in = takes ? t : 1 - t;
        had = true;
    }
    return in;
}
float telephone() { return filmplay::live() ? float(filmstudy::current().held) : -1.f; }
float receiverGrip() {
    films::Shot shot;
    float ms=0, curl=0;
    if (!filmplay::live() || !filmplay::shot(shot,ms)) return -1;
    bool holding=false;
    for (const films::Hold& h:shot.holds) {
        if (h.hand!="right") continue;
        const bool take=h.prop=="telephone";
        if (take==holding || (take ? ms+245.f : ms)<float(h.at)) continue;
        holding=take;
        curl=filmcontact::fingerLoad(ms,h.at,take,0);
    }
    return curl;
}
// `hold lara right two_fingers at MS`: a hand that makes a pistol of itself (grip.h).
void fingers(const films::Shot* shot=nullptr,float ms=0,const std::string* actor=nullptr) {
    grip::pointing().store((std::max)(0.f, in_hand("two_fingers", 260)), std::memory_order_relaxed);
    float edge=0;
    if (shot && actor) for (const films::Hold& h : shot->holds) {
        if (h.hand!="left" || h.who!=*actor || float(h.at)>ms) continue;
        if (h.prop=="book_edge") edge=h.at<=0 ? 1.f : acting::ease((ms-float(h.at))/190.f);
        else if (edge>0) edge*=1.f-acting::ease((ms-float(h.at))/110.f);
    }
    grip::bookEdge().store(edge,std::memory_order_relaxed);
    for(int side=0;side<2;++side)
        contactpose::channel(side).set(shot && actor?contactpose::sample(shot->holds,*actor,side,ms):contactpose::Cue{});
}
// Clothes: `cast lara lara outfit expedition` dresses her for the stages with the film's first picture (filmplay::expedition). If the film
// came by itself she keeps them on, she is on her way there: a flag of the quests, saved with them, knows of it, and in the house she has
// the house's own on again. Any other outfit is the film's alone.
int house = 0;                                                            // what she had on
bool keeps = false, armed = false;                                       // armed: clothes with holsters, and pistols in them
constexpr const char* kFlag = "dressed_for_stages_";
void dress(const std::string& name) {
    armed = name == "expedition";
    const int now = lara_hd_wears(), want = name.empty() ? 0 : name == "expedition" ? filmplay::expedition() : lara_hd_number(name.c_str());
    if (!name.empty() && !want) log("film: she has no clothes called %s", name.c_str());
    if (!want || want == now || !lara_hd_wear(want)) return;               // (the rewards, 15 on, cannot be put on at Home: Caves has its own ready)
    house = now;
    keeps = name == "expedition" && filmplay::came_by_itself();
    if (keeps) g_flags.insert(kFlag + std::to_string(want));
}
void undress() {                                                          // the film is over
    if (house > 0 && !keeps) lara_hd_wear(house);
    lara_hd_holds_over(keeps);
    lara_hd_braid(true);
    lara_hd_pack(true);
    armed = false;
    house = 0;
}
// The level has ended under the film. Who stands in the next one must not be put where this one stood, in a room of that number. What she
// wore goes back as a number only: nothing may be loaded into a level that is over, and the next one loads by it.
void left() {
    if (!before.on) return;
    before.on = false;
    uint8_t* const face = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (house > 0 && !keeps && face) at<int32_t>(face, tr1::IFACE_OUTFIT) = house;
    armed = false;
    house = hang = 0;
}
constexpr int kHouseRooms = 19, kHouseClothes = 2;                        // of the game's own Home; what lies outside came behind them
void at_home_again(uint8_t* lara) {
    if (*reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) != 0 || at<int16_t>(lara, tr1::ITEM_ROOM) >= kHouseRooms) return;
    const auto i = g_flags.lower_bound(kFlag);
    if (i == g_flags.end() || i->compare(0, strlen(kFlag), kFlag)) return;
    const int given = atoi(i->c_str() + strlen(kFlag));
    g_flags.erase(i);
    if (lara_hd_wears() == given) lara_hd_wear(kHouseClothes);          // (unless somebody has dressed her otherwise meanwhile)
}
// `hold lara right pistol [at MS]`: the game's own hand with the gun in it, and the holster of that side empty.
void guns(const films::Shot& s, const std::string& hers, float ms) {
    const char* in[2] = {"", ""};
    int since[2] = {INT_MIN, INT_MIN};
    for (const films::Hold& h : s.holds) {
        const int k = h.hand == "left";
        if (h.who == hers && float(h.at) <= ms && h.at >= since[k]) { in[k] = h.prop.c_str(); since[k] = h.at; }
    }
    lara_hd_holds(in[0], in[1], armed);
}
struct Soles { float step = .66f, apart = .10f, along = 29, across = 12; int last = -1; };      // metres; half a sole, units
std::map<std::string, Soles> soles;
// Before the talks' own acting: true, a film has her.
bool directs(uint8_t* lara) {
    filmstudy::current()={};
    films::Shot s;
    float ms = 0;
    if (!lara || !filmplay::live() || !filmplay::shot(s, ms)) { filmplay::without_her(false); fingers(); film_rigs::forget(); if (lara && before.on) { give_back(lara); undress(); stand_down(lara); hang = 2; } if (lara && hang > 0) { --hang; hang_braid(float(uint16_t(at<int16_t>(lara, tr1::ITEM_ROT_Y))) * (360.f / 65536.f)); } if (lara) at_home_again(lara); return false; }
    static std::string hers;
    static std::vector<films::Cast> all;
    if (begun != filmplay::begun()) {
        begun = filmplay::begun();
        rest={}; book={};
        if (before.on) { give_back(lara); undress(); }
        keep(lara);
        load_clips();
        all.clear();
        film_rigs::forget();
        hers.clear();
        soles.clear();
        if (filmplay::cast(all)) for (const auto& c : all) {
            if (c.kind != "game" && c.kind != "person") continue;
            const bool paws = c.model.find("WOLF") != std::string::npos || c.model.find("DOG") != std::string::npos;
            soles[c.id] = paws ? Soles{.34f, .09f, 13, 11} : Soles{};
        }
        if (all.size()) for (const auto& c : all) if (c.kind == "lara") { hers = c.id; dress(c.wears); }
    }
    film_rigs::tick(s, all, ms);
    lamps(s, ms);
    fingers(&s,ms,&hers);
    films::Pose p = hers.empty() ? films::Pose{} : films::place(s, hers, ms);
    const bool rides = !p.in.empty();                                       // on something of ours: her marks count from a part of it
    if (rides && !film_rigs::ride(p)) p.there = false;
    const bool in_it = p.there && films::shown(s, hers, ms);
    filmplay::without_her(!in_it);
    static int cut_film = -1, cut_shot = -1;
    const bool cut = in_it && (cut_film != begun || cut_shot != s.line);
    cut_film = begun; cut_shot = in_it ? s.line : -1;                      // (behind a shot without her, too)
    // The others' marks without a height: on the level's floor.
    for (const films::Path& q : s.paths) {
        if (q.who == hers || !q.in.empty() || q.at.empty()) continue;
        bool loose = false;
        for (const films::Mark& m : q.at) loose = loose || !m.exact;
        if (!loose) continue;
        films::Pose o = films::place(s, q.who, ms);
        double l[3];
        film_home::to_level(o.p, l);
        int16_t r = int16_t(carriedOff::room_at(int(l[0]), int(l[1]) - 300, int(l[2])));
        if (r < 0) r = at<int16_t>(lara, tr1::ITEM_ROOM);
        const int f = floor_at(int(l[0]), int(l[1]) - 700, int(l[2]), &r);
        if (f != tr1::NO_HEIGHT && std::abs(f - int(l[1])) < 7000) o.p[1] = float((film_home::kStep[1] - f) / film_home::kMetre);
        const auto feet = soles.find(q.who);
        if (feet != soles.end() && o.speed > .1f) {                       // his prints in the snow: one for every step of his way
            const int step = int(o.walked / feet->second.step);
            if (step != feet->second.last) {
                const float a = o.yaw * .01745329f, side = (step & 1 ? 1.f : -1.f) * feet->second.apart * float(film_home::kMetre);
                if (feet->second.last >= 0) filmplay::print({float(l[0]) + std::cos(a) * side, float(l[2]) - std::sin(a) * side, a, feet->second.along, feet->second.across});
                feet->second.last = step;
            }
        }
        o.speed = 0;
        filmplay::stands(q.who, o);
    }
    static std::vector<int> pressed;                                       // `furrow`: a mark every seven centimetres, one into the other
    if (cut || pressed.size() != s.furrows.size()) pressed.assign(s.furrows.size(), -1);
    for (size_t i = 0; i < s.furrows.size(); ++i) {
        float at_[2], way[2], far_ = 0;
        if (!films::furrow_at(s.furrows[i], ms, at_, way, far_) || int(far_ / .07f) == pressed[i]) continue;
        pressed[i] = int(far_ / .07f);
        const float m[3] = {at_[0], 0, at_[1]};
        double l[3];
        film_home::to_level(m, l);
        filmplay::print({float(l[0]), float(l[2]), std::atan2(way[0], way[1]), .075f * float(film_home::kMetre), .5f * s.furrows[i].wide * float(film_home::kMetre), .55f});
    }
    if (!in_it) {                                                          // she waits where she was, and nobody sees her there
        memcpy(lara + tr1::ITEM_POS_X, before.pos, 12);
        to_room(lara, before.room);
        return true;
    }
    guns(s, hers, ms);
    lara_hd_braid(films::shown(s, hers + ".braid", ms));                   // `hide lara.braid`: under a hood it would come through
    lara_hd_pack(films::shown(s, hers + ".pack", ms));                     // `hide lara.pack`: her rucksack, under a cape
    double at_[3];
    film_home::to_level(p.p, at_);
    // On a level way she walks with her own walk (lara_walk.h): the marks become a way in blocks.
    StageCue way;
    way.slate = s.number; way.duration = s.total;
    bool ground = !rides;
    for (const films::Path& q : s.paths) if (q.who == hers && q.in.empty()) for (const films::Mark& m : q.at) {
        double l[3];
        film_home::to_level(m.p, l);
        way.path.push_back({int(m.f * float(s.total)), l[0] / kBlock, l[2] / kBlock, m.yaw});
        ground = ground && !m.exact;
    }
    const films::Playing play = films::playing(s, hers, ms);
    const Stroll walk = play.now ? Stroll{} : stroll({way}, 0, int(ms));
    int x = int(std::lround(at_[0])), y = int(std::lround(at_[1])), z = int(std::lround(at_[2]));
    if (walk.on) { x = int(std::lround(walk.x * kBlock)); z = int(std::lround(walk.z * kBlock)); }
    int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    int h = floor_at(x, y - 700, z, &room);
    if (h == tr1::NO_HEIGHT || std::abs(h - y) > 7000) {
        const int r = carriedOff::room_at(x, y - 200, z);
        if (r >= 0) { room = int16_t(r); h = floor_at(x, y - 700, z, &room); }
    }
    if (ground && h != tr1::NO_HEIGHT && std::abs(h - y) < 7000) y = h;
    to_room(lara, room);
    at<int32_t>(lara, tr1::ITEM_POS_X) = x; at<int32_t>(lara, tr1::ITEM_POS_Y) = y; at<int32_t>(lara, tr1::ITEM_POS_Z) = z;
    at<int16_t>(lara, tr1::ITEM_ROT_X) = at<int16_t>(lara, tr1::ITEM_ROT_X + 4) = 0;
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_of(p.yaw);
    lara_stand(lara);
    {
        films::Pose real = p;
        real.p[0] = float((x - film_home::kStep[0]) / film_home::kMetre); real.p[1] = float((film_home::kStep[1] - y) / film_home::kMetre); real.p[2] = float((z - film_home::kStep[2]) / film_home::kMetre);
        real.speed = -1;
        filmplay::stands(hers, real);
    }

    street::Frame f{};
    bool staged = false;
    if (walk.on) { if (const auto c = poses::bank().find(0, lara_walk::kNames[walk.now.clip])) { f = c->at(walk.now.frame); staged = f.n == 15; } }
    else if (play.now) {
        if (const auto c = clip_of(play.now->clip)) {
            f = c->sample((std::max)(0.f, play.at) * 30.f);
            staged = f.n == 15;
            const auto w = play.was ? clip_of(play.was->clip) : poses::bank().find(0, "stage.poise");
            // What a shot begins with is there with its first picture: before the cut nobody saw what she did.
            const float much = play.was ? play.much : play.now->at <= 0 ? 1.f : films::clamp01((ms - float(play.now->at)) / (std::max)(1.f, float(play.now->blend)));
            if (staged && w && much < 1) { const street::Frame o = w->sample((play.was ? play.before : ms * .001f) * 30.f); if (o.n == 15) street::blend(f, o, f, much); }
        } else { static std::set<std::string> told; if (told.insert(play.now->clip).second) log("film: she has no clip %s", play.now->clip.c_str()); }
    }
    // Without a clip she stands and does nothing, her arms hang (posture.h); as much of her as still does so while a clip begins.
    float idle = staged ? !walk.on && play.now && play.now->at > 0 && !play.was ? 1 - films::clamp01((ms - float(play.now->at)) / (std::max)(1.f, float(play.now->blend))) : 0.f : 1.f;
    if (!staged) if (const auto c = poses::bank().find(0, "stage.poise")) { f = c->sample(ms * .030f); staged = f.n == 15; }
    acting::Pose look = filmface::face(s, hers, ms, filmstage::voices());
    filmface::waking(look, play);
    const float own[2] = {look.turn, look.nod};
    // Head and eyes go to somebody, to the lens or a place; the chest follows a little.
    for (const films::Look& l : s.looks) {
        if (l.who != hers || float(l.at) > ms) continue;
        float q[3] = {l.p[0], l.p[1], l.p[2]};
        if (!l.point) {
            if (l.target == "ahead") { const float k = films::eased((ms - float(l.at)) / 700.f, films::Both); look.turn = films::mix(look.turn, own[0], k); look.nod = films::mix(look.nod, own[1], k); continue; }
            if (l.target == "lens") { const films::View v = films::camera(s, ms, [&](const std::string& who) { return filmplay::where(s, who, ms); }); memcpy(q, v.eye, sizeof q); }
            else { const films::Pose o = films::place(s, l.target, ms); if (!o.there) continue; memcpy(q, o.p, sizeof q); q[1] += 1.55f; }
        }
        double t[3];
        film_home::to_level(q, t);
        const double dx = t[0] - x, dz = t[2] - z, dy = (y - 690) - t[1];
        const float side = films::turn(p.yaw, float(std::atan2(dx, dz) * 57.29578)), up = float(std::atan2(dy, std::hypot(dx, dz)) * 57.29578), k = films::eased((ms - float(l.at)) / 700.f, films::Both);
        // From where she looks just now, not from straight ahead: the second look of a shot used to begin with a jerk back to the middle.
        look.turn = films::mix(look.turn, (std::max)(-74.f, (std::min)(74.f, side)), k); look.nod = films::mix(look.nod, (std::max)(-30.f, (std::min)(30.f, up)), k);
        look.look *= 1 - k;
    }
    if (staged) {
        const auto turn = [&](int joint, float pitch, float yaw, float roll) {
            const auto angle = [](float d) { return uint32_t(int(std::lround(d * (1024.f / 360.f)))) & 1023; };
            f.rot[joint] = street::encode(street::decode((angle(pitch) << 20) | (angle(yaw) << 10) | angle(roll)) * street::decode(f.rot[joint]));
        };
        const float chest = look.turn * .22f;
        // fit_ takes have already been solved against world-space contacts.
        // Do not layer a second spine turn onto those wrist and foot locks.
        const bool fitted = play.now && play.now->clip.compare(0,4,"fit_")==0;
        if (!fitted) {
            turn(7, -look.lean, look.shoulder + chest, -look.tilt * .31f);
            turn(14, look.lean + look.nod, look.turn - chest - look.shoulder, look.tilt);
        }
        float near_[2];
        for (int k = 0; k < 2; ++k) near_[k] = films::mix(posture::kTouches, posture::kHolds, films::held(s, hers, k ? "left" : "right", ms));
        const bool lying = play.now && play.now->clip == "t_seat_aim";
        if (lying) recline(f, play.at);
        else { rest.last=-1; book.last=-1; }
        auto& phone=filmstudy::current();
        phone=filmstudy::phone(s,hers,ms);
        const bool rising=play.now && play.now->clip=="fit_reach" && play.at<3;
        if (rising || phone.weight>0) {
            posture::Joint j[posture::Pieces];
            if (posture::pieces(f,j)) {
                if (rising) filmstudy::rest(j,1-posture::soft((play.at-1.75f)/1.25f));
                filmstudy::answer(j,phone,{float(x),float(y),float(z)},p.yaw*.01745329f);
                for (int i=8;i<=10;++i) f.rot[i]=street::encode(j[i-1].r.inv()*j[i].r);
            }
        }
        const float body = (lying || fitted || phone.weight>0) ? 0.f : walk.on ? posture::kWalks : 1.f;
        if (home_draw::stage(home_draw::player, lara, 1409, f, body, idle, true, near_))
            home_draw::cache().sample[home_draw::player].cinema=true;
        hands(hers, f, x, y, z, p.yaw, lying ? play.at : -1.f);
        if (cut) { joints(lara, f, p.yaw); hang_braid(p.yaw); }
    }
    acting::channel().publish(look);
    return true;
}
}  // namespace film_live
