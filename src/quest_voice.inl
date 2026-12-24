// The words of the quests as recordings (speech.h). Inside quest.cpp, simulation thread only. What has no recording is read, as ever.
// (QUEST_SPEECH: quest.cpp has found speech.h, at its top, outside every namespace.)
namespace spoken {
uint32_t line = 0;                  // the one that is heard
int mouth = -1;                     // whose: he may walk while he speaks. -1: nobody's place

uint64_t key(const Line& l) {
#ifdef QUEST_SPEECH
    return l.speaker.empty() || l.words.empty() ? 0 : speech::key(l.speaker.c_str(), l.words.c_str());
#else
    (void)l;
    return 0;
#endif
}
// Read ahead: this line and the one after it, so that neither comes late.
void ready(const Talk& t, int from) {
#ifdef QUEST_SPEECH
    for (int k = from; k < from + 2 && k < int(t.lines.size()); ++k) if (const uint64_t q = key(t.lines[size_t(k)])) speech::ready(q);
#else
    (void)t; (void)from;
#endif
}
// Milliseconds it takes; 0: nobody has recorded it.
int length(const Line& l) {
#ifdef QUEST_SPEECH
    const uint64_t q = key(l);
    return q ? speech::length_ms(q) : 0;
#else
    (void)l;
    return 0;
#endif
}
void stop(int fade) {
#ifdef QUEST_SPEECH
    if (line) speech::stop(line, fade);
#else
    (void)fade;
#endif
    line = 0;
    mouth = -1;
}
// Where a person speaks: at the height of his mouth.
bool place(int npc, float at_[3]) {
    street::Pose p;
    if (npc < 0 || !folk::pose(size_t(npc), p)) return false;
    at_[0] = p.x; at_[1] = p.y - 640; at_[2] = p.z;
    return true;
}
// Who speaks is heard from where he stands; on a telephone from the receiver; Lara always near, and lower when it is to herself. She also rings
// people up herself, in the middle of a talk with somebody else (`rings`: ninth_2, clarinet_2). And somebody whose place is far off is heard
// near her all the same: a parrot, a clerk behind his window and a bride have no place of their own either.
void say(const Talk& t, size_t i) {
#ifdef QUEST_SPEECH
    const Line& l = t.lines[i];
    const uint64_t q = key(l);
    line = 0;
    if (!q || !speech::length_ms(q)) return;
    const bool hers = l.speaker == "lara", call = t.on == Trigger::kCall;
    bool alone = t.captions;
    for (const Line& o : t.lines) alone = alone && (o.speaker == "lara" || o.speaker.empty());
    const int who = hers || call ? -1 : g_script.npc_index(l.speaker);
    float at_[3];
    bool there = place(who, at_);
    uint8_t* const lara = tr1::lara_item();
    if (there && lara && !t.captions) {
        const auto a = street_pose(lara);
        there = std::hypot(at_[0] - a.x, at_[2] - a.z) < 14 * errand::kMetre;
    }
    const bool line_ = !hers && (call || l.speaker == t.rings);
    there = there && !line_;
    line = speech::say(q, there ? at_ : nullptr, line_ ? speech::Telephone : alone ? speech::Herself : speech::Face);
    mouth = there ? who : -1;
    log("quest: %s speaks%s, %d ms: %.60s", l.speaker.c_str(), line_ ? " on the telephone" : "", speech::length_ms(q), l.words.c_str());
#else
    (void)t; (void)i;
#endif
}
// What is said in the panel, by its words: how long it takes in ticks, 0: nobody has recorded it. npc -1: Lara.
int word(int npc, const std::string& words) {
#ifdef QUEST_SPEECH
    if (words.empty() || npc >= int(g_script.npcs.size())) return 0;
    const uint64_t q = speech::key(npc < 0 ? "lara" : g_script.npcs[size_t(npc)].id.c_str(), words.c_str());
    const int ms = speech::length_ms(q);
    if (!ms) return 0;
    stop(60);
    float at_[3];
    const bool there = place(npc, at_);
    line = speech::say(q, there ? at_ : nullptr, speech::Face);
    mouth = there ? npc : -1;
    return ms * 30 / 1000 + 1;
#else
    (void)npc; (void)words;
    return 0;
#endif
}
void soon(int npc, const std::string& words) {
#ifdef QUEST_SPEECH
    if (!words.empty() && npc < int(g_script.npcs.size())) speech::ready(speech::key(npc < 0 ? "lara" : g_script.npcs[size_t(npc)].id.c_str(), words.c_str()));
#else
    (void)npc; (void)words;
#endif
}
// Every tick: the voice goes with him.
void tick() {
#ifdef QUEST_SPEECH
    float at_[3];
    if (line && mouth >= 0 && place(mouth, at_)) speech::move(line, at_);
#endif
}
} // namespace spoken
