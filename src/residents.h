// Versioned, local-only exchange with the optional Home companion (laras_home/world).
// No pointers, commands, level writes, arbitrary destinations or credentials cross this boundary.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace trmod { namespace residents {
constexpr uint32_t magic = 0x38575254;  // TRW8
constexpr int capacity = 8;
enum Event : uint32_t { Arrival, Greeting, Hit, Witness, Alarm, Recovered, ApologyAccepted, ApologyRefused };
enum Activity : uint32_t { Routine, Rest, Observe, Stroll, Hurry };
enum Mood : uint32_t { Calm, Cheerful, Tired, Wary, Angry, Scared };
struct Header {
    uint32_t version, owner, heartbeat, session, ticks, count;
    char lang[8];
};
enum Perception : uint32_t { None, Heard, Saw };
struct Recollection {
    uint32_t minute, sense;
    char actor[48];
};
struct Memory {
    Recollection events[4]{};
    bool remember(uint32_t minute, bool visible, const char* id){
        auto& last=events[0];
        const bool known=visible && id && id[0] && std::strlen(id)<sizeof(last.actor);
        // A second sound in the same minute cannot erase a positive sighting.
        if(last.sense && last.minute==minute && (!known || (last.sense==Saw && !std::strcmp(last.actor,id))))return false;
        for(int n=3;n>0;--n)events[n]=events[n-1];
        last={minute,visible?Saw:Heard,{}};
        if(known)std::memcpy(last.actor,id,std::strlen(id)+1);
        return true;
    }
};
inline bool sees(float distance,float forward,bool clear){
    return clear && distance<3550 && forward>=.32f*distance;
}
struct HeardLine {
    uint32_t serial,minute;
    wchar_t name[48],text[192];
};
constexpr int history=48;
struct Sample {
    char id[48];
    uint32_t item, room, distance, revision, event, hp, state, flags, neighbours;  // route (1), talk target (2), audible (4), area (bits 3-4)
    uint32_t current;
    uint64_t available;
    uint32_t duty, destination, departure, phase;
    Memory memory;
};
struct Plan {
    char id[48];
    uint32_t item, session, revision, activity, mood, aggression, courage, warmth, trust, energy, stage, action, reply;
    uint32_t discussedKind, discussedMinute, questStamp;
    char name[64], line[384];
};
struct Social {
    uint32_t minute, due;
    int32_t affinity;
    uint32_t event, lastContact, encounter;
    char teller[48],origin[48],subject[48],contact[48],partner[48];
    uint32_t vague;
    char oldTeller[48],oldOrigin[48];
    uint32_t priorIncidents, incidentTalks, reportTalks;
};
struct Question {
    uint32_t serial,item,revision;
    wchar_t text[242];
};
struct QuestCard {
    uint32_t stamp;
    char topic[40],type[12],phase[24];
    wchar_t cue[136],line[3][96];
};
// Somebody of Kingsmere: what Lara asks him, and what he says (city_talk.inl, laras_home/world/citizens.py).
struct CitizenAsk {
    uint32_t serial, citizen, minute, place, partner, flags;    // 1 a question, 2 two of them overheard, 4 rain
    wchar_t text[242];
};
struct CitizenLine { uint32_t who; wchar_t text[192]; };
struct CitizenSaid {
    uint32_t serial, citizen, source, trust;                    // source: 1 built in, 2 a model
    wchar_t name[48];
    CitizenLine line[4];
};
struct Packet {
    Header header;
    Sample people[capacity];
    Plan plans[capacity];
    HeardLine lines[history];
    Social social[capacity];
    Question question;
    QuestCard quests[capacity][3];
    CitizenAsk ask;
    CitizenSaid said;
};
static_assert(sizeof(Header) == 32 && sizeof(Sample) == 336 && sizeof(Plan) == 560 && sizeof(HeardLine)==488 && sizeof(Social)==376 && sizeof(Question)==496 && sizeof(QuestCard)==928 &&
              sizeof(CitizenAsk)==508 && sizeof(CitizenSaid)==1664 && offsetof(Packet,ask)==56400 && sizeof(Packet)==58576,
              "Update the companion protocol together with this layout");

template<size_t N> inline bool plain(const char (&s)[N]) {
    if (!s[0] || s[N-1]) return false;
    for (int i=0; s[i]; ++i)
        if (static_cast<uint8_t>(s[i]) < 32 || s[i] == 127) return false;
    return true;
}
inline bool accepts(const Plan& p, uint32_t session, const std::string& id, int item, uint32_t revision) {
    return p.session == session && p.item == uint32_t(item) && p.revision == revision &&
        plain(p.id) && id == p.id && plain(p.name) && plain(p.line) && p.activity <= Hurry && p.mood <= Scared && p.action <= 64 &&
        p.aggression <= 100 && p.courage <= 100 && p.warmth <= 100 && p.trust <= 100 && p.energy <= 100;
}
inline bool fresh(const Header& h, uint32_t now) {
    return h.version == magic && h.owner && now - h.heartbeat < 2500;
}
inline int pace(const Plan& p, int normal) {
    if (p.activity == Stroll || p.energy < 18) return (normal * 3 + 3) / 4;
    if (p.activity == Hurry && normal < 165) return normal + normal / 5;
    return normal;
}
// A person's authored disposition is stable. Distress and trust can temper the reaction.
// Gender, name and dialogue have no influence on it.
enum Response { Watch, Leave, Protest, Confront };
inline Response reaction(const Plan& p, bool witness, int hits) {
    if (p.mood == Scared || p.courage < 25 || p.energy < 15) return Leave;
    if (witness) return p.courage < 42 ? Leave : Watch;
    int anger = int(p.aggression) + (hits > 1 ? 12 : 0) - int(p.trust)/5;
    if (anger >= 80 && p.courage >= 70 && hits > 1) return Confront;
    if (anger >= 46 && p.courage >= 40) return Protest;
    return p.courage < 50 ? Leave : Watch;
}
} } // namespace trmod::residents
