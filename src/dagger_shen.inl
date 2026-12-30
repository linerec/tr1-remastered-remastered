// Inside city_rooms.cpp. All reads of story state are on the control thread.
namespace tea {
bool showtime() { return year::weekday(year::today()) == 5 && g.scene.hour >= 18; }
bool tonight() { return quest_flag("dagger_shen") && !quest_flag("dagger_play"); }
bool away() {
    return tonight() || (quest_flag("dagger_door") && !quest_flag("dagger_wish")) ||
           (quest_knows("wall_done") && !quest_flag("wall_home")) || (quest_flag("wall_home") && showtime());
}
void take(const Room& r, const Use& u) {
    auto is = [&](const char* word) { return !strncmp(u.name, word, 16); };
    if (is("shen_sit")) {
        if (auto* it = tr1::lara_item()) {
            const auto& h = *r.house;
            const auto o = outside(h, {-2.16f,0,-1.17f});
            bench::sit({o.x,o.y,o.z,h.along[0],h.along[1],.22f*M,.22f*M}, it);
            shen::chair = bench::owns(it);
            shen::sipping = false;
            shen::lift = 0;
        }
    } else if (is("shen_buy")) {
        if (quest_flag("shen_cup")) g.now.say("shen_left");
        else if (!machines::pay(50)) g.now.say("shen_short");
        else {
            quest_set_flag("shen_cup",true);
            g.now.sound("mug_down",u.p);
            g.now.say(away() ? "shen_honour" : "shen_paid");
        }
    } else {
        g.now.sound("paper_big",u.p,.4f);
        g.now.say(is("shen_photo") ? "shen_uncle" : is("shen_joke") ? "shen_tag" :
                  is("shen_fleet") ? "shen_lines" : tonight() ? "shen_now" : "shen_poster");
    }
}
void tick() {
    if (!shen::chair) return;
    if (!bench::busy() || g.here < 0) { shen::chair = shen::sipping = false; return; }
    if (!shen::sipping) return;
    const float p[] = {-2.16f,1.18f,-1.17f};
    const float before = shen::lift;
    shen::lift += kTick;
    if (before < .75f && shen::lift >= .75f) {
        g.now.sound("tea_sip",p);
        quest_set_flag("shen_cup",false);
    }
    if (shen::lift >= 2.5f) {
        shen::sipping = false;
        g.now.sound("mug_down",p,.55f);
        g.now.say("shen_empty");
    }
}
void dress(int room, std::vector<roomgl::Extra>& extras) {
    auto put = [&](const char* name, float x, float y, float z, float tip = 0) {
        roomgl::Extra e;
        e.room = room; e.model = play::model(name);
        e.p[0] = x; e.p[1] = y; e.p[2] = z;
        e.q[2] = std::sin(.5f*tip); e.q[3] = std::cos(.5f*tip);
        if (e.model >= 0) extras.push_back(e);
    };
    if (!quest_flag("dagger_shen") && !quest_flag("dagger_play") && year::weekday(year::today()) < 5)
        put("shen_head",0,2.39f,-7.2f);
    if (tonight() && quest_flag("shen_bill")) put("shen_slip",1.46f,1.77f,-.22f);
    if (quest_flag("shen_cup") || shen::sipping) {
        const auto c = shen::cup();
        put("shen_cup",-2.16f+c.forward,c.height,-1.17f-c.left,c.tip);
    }
}
}
