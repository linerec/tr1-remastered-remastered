#include "city_under.h"

namespace trmod { namespace city { namespace under {
namespace {
constexpr float pi = 3.14159265f;
float ghost(const Line& l) { return 145.f - l.distance(); }
float sway(const Line& l) {
    const float t = l.travel();
    return l.speed() * (.026f * std::sin(3.7f*t) + .048f * std::sin(18*t) * clamp(1-std::fabs(t-8.2f)));
}
}

void eyes(const Line& l, float* from, float* look) {
    if (l.stair >= 0) {
        const float t = float(l.stair) / Whole, u = l.rise ? t : 1-t, a = u*6*pi;
        from[0] = 1.29f*std::sin(a); from[1] = 1.54f + u*8.64f + .018f*std::sin(t*48*pi); from[2] = -2.35f + 1.29f*std::cos(a);
        const float b = a + (l.rise ? 1.f : -1.f);
        look[0] = 1.29f*std::sin(b); look[1] = from[1] + (l.rise ? .16f : -.72f); look[2] = -2.35f + 1.29f*std::cos(b);
        return;
    }
    const float t = l.travel(), glance = ease((t-11)/3) * ease((23-t)/3);
    from[0] = -1.51f; from[1] = 1.54f + .013f*l.speed()*std::sin(t*11); from[2] = -3.77f+sway(l);
    look[0] = 2.66f - 4.17f*glance; look[1] = 1.28f + .12f*glance; look[2] = -6.1f + sway(l)*2;
}

void dress(const Line& l, int at, int room, roomgl::State&, std::vector<roomgl::Extra>& out) {
    const auto put = [&](const char* name, float x, float y, float z, float yaw = 0, float tilt = 0) {
        roomgl::Extra a = {};
        a.room = room; a.model = roomgl::model(name);
        if (a.model < 0) return;
        a.p[0] = x; a.p[1] = y; a.p[2] = z;
        a.q[1] = std::sin(.5f*yaw); a.q[2] = std::sin(.5f*tilt); a.q[3] = std::cos(.5f*(yaw+tilt));
        out.push_back(a);
    };
    const float t = l.time();
    if (at == Down || at == Up) {
        char name[16];
        sprintf_s(name, "ku_dot%d%d", at-Down, l.minutes());
        for (int s : {-1, 1}) put(name, 4.f*s, 2.63f, -8, s*pi*.5f);
        const float x = l.offset(), blow = l.night ? 0 : ease((t-1)/3)*ease((10-t)/4) + ease((t-28)/4)*ease((40-t)/6);
        if (!l.night && x < -21.f && t > 1) {
            const size_t before = out.size();
            put("ku_beam", -13.38f, .46f, -12.02f);
            if (out.size()>before) out.back().scale = .15f + .85f*ease((t-1)/1.75f);
        }
        if (!l.night && std::fabs(x) < 23) {
            put("ku_stock", x, 0, -10.54f);
            put("ku_left", x-.73f*l.door(), 0, -10.46f);
            put("ku_right", x+.73f*l.door(), 0, -10.46f);
        }
        for (int j = 0; j < 3; ++j) {
            put("ku_paper", -5.f+j*5.2f+.43f*blow, .009f+.16f*blow, -9.54f+.12f*j+.23f*blow, 0, blow*std::sin(t*13+j));
            if (l.night || t>36) put("ku_mouse", 8*std::sin(.43f*t+j), -.814f, -12.3f+.16f*j);
        }
    } else if (at == Car) {
        const float d = l.distance();
        for (int i = -1; i <= 1; ++i) {
            const float x = 6.f*i-std::fmod(d+3, 6.f)+3;
            if (std::fabs(ghost(l)-x)>8 && d>8 && d<328) put("ku_wire", x, 0, -6.74f);
        }
        const char* stop[] = {"ku_stop0", "ku_stop1"};
        if (d < 16) put(stop[l.end], -d, 0, -7.18f);
        if (std::fabs(ghost(l)) < 16) put("ku_stop2", ghost(l), 0, -7.18f);
        if (d > 320) put(stop[1-l.end], 336-d, 0, -7.18f);
    } else if (at == Lost && !l.found) put("ku_return", -2, 1.04f, -1.33f);
    else if (at == Hall || at == Central || at>=H2) {
        put("ku_hour", -2.95f, 2.62f, -6.95f, 0, -l.hour*pi/6);
        put("ku_min", -2.95f, 2.62f, -6.94f, 0, -l.hour*2*pi);
        if (l.ticket) put("ku_single", 3.32f, .83f, -2.75f);
    }
}

void people(const Line& l, int at, const rooms::House& h, std::vector<Person>& out) {
    if (!people_ready()) return;
    const auto guest = [&](const char* job, int id, float x, float z, float yaw, Act act, float walked = 0) {
        if (out.size() >= kPeople) return;
        Person q = {};
        const uint32_t seed = 7921u + id*23u;
        q.look = uint16_t(people_look(job, seed));
        q.wears = people_wears(q.look, seed);
        PersonState& p = q.now;
        p.p[0] = h.o[0]+434*(h.along[0]*x+h.along[1]*z); p.p[1] = h.o[1]; p.p[2] = h.o[2]+434*(h.along[1]*x-h.along[0]*z);
        p.yaw = std::atan2(h.along[1], -h.along[0])-yaw;
        p.act = act; p.flags = 128; p.walked = walked;
        p.since = l.time()+id*.61f; q.before = act;
        if (at == Car) p.sway[0] = int8_t(sway(l)*700);
        q.was = p;
        out.push_back(q);
    };
    if (at == Hall || at == Central || at>=H2) {
        guest("railway.f", at+6, -3, -6.16f, 0, ActCounter);
        guest("railway.m", at+3, -1.22f, -4.58f, .62f, ActWait);
    } else if (at == Down || at == Up) {
        if (l.night) return;
        const bool rush = (l.hour > 7 && l.hour < 10) || (l.hour > 16 && l.hour < 19);
        const float t = l.time(), x = l.offset();
        if (l.hour >= 8 && l.hour < 22) guest("busker", 14, 10.46f, -6.86f, pi, ActBusk);
        guest("officewoman", 2, 6.47f, -6.56f, pi, ActSitRead);
        guest("oldman", 18, -7.54f, -6.56f, pi, ActSit);
        if (rush) {
            guest("officeman", 17, -6.55f, -6.56f, pi, ActSitRead);
            guest("youngwoman", 5, 8.55f, -7.41f, 3.62f, ActPapers);
            guest("docker", 7, -8.83f, -8.23f, 2.61f, ActWait);
        }
        if (std::fabs(x)<15) guest("woman", 8, x+.76f, -12.98f, 0, ActSitRead);
        for (int s : {-1, 1}) {
            // Alight on the outer half of each opening. Wind in towards the passage.
            const float a = clamp((t-10.1f)/3.3f), b = clamp((t-16.f)/3.2f);
            const float c = clamp((t-14)/7), d = clamp((t-48)/8);
            if (t<21 && x > -17)
                guest(s<0 ? "man" : "youngwoman", 21+s, x+s*(3.22f+1.1f*ease(2*a-1)-3.42f*ease(c*2)), -11.84f+3.8f*a+4.99f*ease(c),
                      -s*1.24f*std::sin(c*pi), a>0 ? ActWalk : ActWait, a*4+c*6);
            if (x<17 || t>48)
                guest(s<0 ? "officewoman" : "man", 31+s, s*(t>48 ? .74f+2.08f*d : 2.82f)+(t>48 ? 0 : x*b),
                      t>48 ? -3.32f-5.03f*d : -8.35f-3.7f*b, pi, (b>0 && b<1) || (d>0 && d<1) ? ActWalk : ActWait, b*3.7f+d*5.46f);
        }
    } else if (at == Car) {
        guest("officeman", 6, .17f, -4.91f, 0, ActSitRead);
        guest("youngwoman", 9, 1.43f, -4.91f, 0, ActChairThink);
        guest("oldwoman", 11, 4.63f, -4.91f, 0, ActSit);
        guest("docker", 5, .6f, -2.79f, pi, ActSitRead);
        guest("woman", 7, 5.65f, -2.79f, pi, ActChairYawn);
    }
}
} } }
