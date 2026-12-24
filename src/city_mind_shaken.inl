// Somebody has fired in the room they are in. Part of city_mind_act.cpp; what happens in the street is city_mind_alarm.inl's.
//
// Within four walls there is one way out, and it is a short one. They start, and look; then most are out of the door, whoever has a
// child with him first, and some stay down where they are until they dare. Whoever works there gets down behind the counter, comes
// up again when it has been still for a while, and stays: it is his shop.
void shaken(int i, uint32_t deed) {
    Slot& a = slot[size_t(i)];
    if (a.play >= 0) end_play(a.play);
    a.group = 0;
    a.al = 0;
    a.shaken = g.now.seconds + .1 + .5 * share(a.who, deed);
    call_[size_t(i)] = 1;
}
bool out_of_here(int i, Move& m) {
    Slot& a = slot[size_t(i)];
    if (!inside(i)) { a.shaken = 0; return false; }
    const double t = g.now.seconds - a.shaken;
    const bool sits = body(i).doing == walkers::Sit, serves = indoor(i).within == walkers::AtCounter;
    const float r = share(a.who, 0x5A1), cou = float(person(a.who).cou);
    const auto does = [&](uint8_t act, float seconds, uint8_t look) { m = {act, city::MannerNervous, look, kNoWhere, seconds, 0}; return true; };
    if (t < 0) return does(kActNone, float(-t) + .02f, LookLara);
    if (t < 1.1) return does(sits ? uint8_t(city::ActChairNervous) : uint8_t(city::ActAghast), float(1.12 - t), LookLara);
    const bool child = with_child(i), down = serves || (!child && r < .10f + .0022f * (50 - cou));        // on the floor, behind the bar
    const double up = 1.1 + (serves ? 16 + 14 * r : 6 + 9 * r);
    if (down && t < up) return does(city::ActCower, float(up - t) + .02f, LookDown);
    if (serves) {
        if (t < up + 5) return does(city::ActHearNervous, float(up + 5 - t) + .02f, LookAround);
        a.shaken = 0;
        return false;
    }
    m = {uint8_t(child || cou > 34 ? city::ActWalk : city::ActFlee), city::MannerBrisk, LookAhead, kBackAt, 6, 0};
    m.haste = 1;
    return true;
}
