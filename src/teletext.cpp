// See teletext.h.
#include "teletext.h"
#include "account.h" // JOY account
#include "fame_hooks.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "almanac.h"
#include "year_air.h"

namespace trmod { namespace teletext {
int overflowed = 0;
std::string overflowing;
namespace {
using exchange::Event;
using exchange::Flag;
#include "teletext_font.inl"
// Control codes: each takes the place of a letter.
#define RED "\x01"
#define GRN "\x02"
#define YEL "\x03"
#define BLU "\x04"
#define MAG "\x05"
#define CYN "\x06"
#define WHT "\x07"
#define FLA "\x08"
#define STE "\x09"
#define TALL "\x0D"
#define HIDE "\x18"
#define NEWBG "\x1D"
uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
std::string f(const char* fmt, ...) {
    char t[200];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    return t;
}
std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
const char* const kDay[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
const char* const kMonth[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

struct Pen {
    Grid& g;
    void at(int row, int col, const std::string& s) {
        for (size_t i = 0; i < s.size(); ++i) {
            if (col + int(i) >= kCols || row >= kRows) { overflowed += int(s.size() - i); overflowing = s; return; }
            g.c[row][col + int(i)] = uint8_t(s[i]);
        }
    }
    void mosaic(int row, int col, int bits) {
        if (row < kRows && col < kCols) g.c[row][col] = uint8_t(0x20 + (bits & 31) + (bits & 32 ? 0x40 : 0));
    }
    // Letters of blocks: three rows high, three places each.
    void big(int row, int col, char colour, const std::string& s) {
        for (int r = 0; r < 3; ++r) g.c[row + r][col] = uint8_t(colour + 16);
        std::vector<uint8_t> dot(size_t(9 * 2 * kCols), 0);
        int x = 0;
        for (char c : s) {
            if (c == ' ') { x += 4; continue; }
            for (int j = 0; j < 9; ++j)
                for (int i = 0; i < 5; ++i)
                    if (kGlyph[c - 32][j] >> (4 - i) & 1) {
                        if (x + i < 2 * (kCols - col - 1)) dot[size_t(j * 2 * kCols + x + i)] = 1;
                        else ++overflowed;
                    }
            x += c == 'I' || c == '1' ? 5 : 6;
        }
        for (int r = 0; r < 3; ++r) for (int c = 0; c < kCols - col - 1; ++c) {
            int b = 0;
            for (int k = 0; k < 6; ++k) b |= dot[size_t((r * 3 + k / 2) * 2 * kCols + c * 2 + k % 2)] << k;
            if (b) mosaic(row + r, col + 1 + c, b);
        }
    }
    void rule(int row, char colour, int bits = 12) {
        g.c[row][0] = uint8_t(colour + 16);
        for (int c = 1; c < kCols; ++c) mosaic(row, c, bits);
    }
    void title(const std::string& s, char colour, char under) { big(1, 0, colour, s); rule(4, under, 3); }
    void foot(const char* r, const char* gr, const char* y, const char* b) {
        at(24, 0, std::string(RED) + r + GRN + gr + YEL + y + CYN + b);
    }
    void lines(int row, const char* colour, std::initializer_list<const char*> list) {
        for (const char* s : list) {
            if (*s) at(row, 0, std::string(colour) + s);
            ++row;
        }
    }
};
std::string ferry_line(const Exchange::Sailing& s) {
    return f("%s %02d%02d %s%-13s%s",
        s.cancelled ? RED
        : s.gone    ? CYN
                    : WHT,
        s.at / 60, s.at % 60,
        s.cancelled ? RED
        : s.gone    ? CYN
                    : YEL,
        s.to,
        s.cancelled ? FLA "CANCELLED" STE
        : s.gone    ? "GONE"
                    : GRN "ON TIME");
}

Story story(const char* title, std::initializer_list<const char*> body) {
    Story s;
    s.title = title;
    int i = 0;
    for (const char* b : body) if (i < 6) s.body[i++] = b;
    return s;
}
Story of_event(const Exchange& x, const exchange::Happened& h, bool aloud) {
    const std::string where = aloud ? "a street in the town" : *x.street(h.a) ? x.street(h.a) : "the riverside",
                      box = aloud ? "the corner" : x.box_street(h.a).empty() ? "Dock Road" : x.box_street(h.a);
    Story s;
    const auto put = [&](const std::string& t, std::initializer_list<std::string> b) {
        s.title = t;
        int i = 0;
        for (const auto& q : b)
            if (i < 6) s.body[i++] = q;
    };
    switch (Event(h.what)) {
    case Event::FirstCall:
        put("TELEPHONE USED CORRECTLY", {"A woman was seen in the box on", box + ", holding the right",
                                            "end of the receiver.", "", "Kingsmere Telephones say it does", "happen."});
        break;
    case Event::BoxRang:
        put("NOBODY ANSWERS", {"The box on " + box + " rang", "twelve times. Residents counted.", "",
                                  "\"It was the best thing on all week,\"", "said a man who lives opposite, and",
                                  "does not own a television."});
        break;
    case Event::Swim:
        put("RIVER: ONE IN, ONE OUT",
            {"A woman with a plait went into the", "river in her boots. She came out", "looking as if it had been the",
                "river's idea.", "", "The baths are on Bathhouse Road."});
        break;
    case Event::Knock:
        put("STREET FURNITURE MOVES",
            {"Something that has stood on", where + " for years", "is now standing somewhere else.", "",
                "The council asks whoever it was to", "keep the lid."});
        break;
    case Event::Crash:
        put("LAMP POST ONE, MOTORIST NIL",
            {"A car and a lamp post met on", where + ".", "", "The lamp post was there first and",
                "has several witnesses. The road is", "open. The boot is not."});
        break;
    case Event::Speeding:
        put("HAT RECOVERED", {"A hat has been found on", where + ".", "Its owner says a car went by.", "",
                                 "He did not see the car. He saw the", "hat leave."});
        break;
    case Event::Climb:
        put("WOMAN ON ROOF ENJOYS VIEW", {"A woman was seen on a roof near", where + ".", "",
                                             "Asked to come down, she said she", "was going to anyway."});
        break;
    case Event::Shots:
        put("IT WAS A CAR, SAY POLICE", {"Bangs heard on", where + " were a car.", "",
                                            "Asked what sort of car, police said", "a loud one, with two pistols."});
        break;
    case Event::Found:
        put("DIRECTORY MOVED", {"Somebody has looked behind the", "telephone directory in the box on", box + ".", "",
                                   "Until now it was thought that", "nothing was kept there."});
        break;
    case Event::TapePlayed:
        put("PAUSE BUTTON IS A HIT",
            {"A recording made on a kitchen", "machine was heard all over town at",
                "nine. It includes several mistakes.", "", "Shops report people asking for the", "mistakes."});
        break;
    case Event::Request:
        put("RECORD PLAYED FOR STRANGER", {"Radio Kingsmere has played a record", "for somebody who was standing",
                                              "somewhere.", "", "Three people have written in to say", "it was them."});
        break;
    case Event::Storm:
        put("IT IS RAINING HARD", {"It is raining hard. Readers near a", "window will know this already.", "",
                                      "The Harbour Office asks passengers", "not to ask.", "See page 407."});
        break;
    default: put("NOTHING TO REPORT", {"There is nothing to report."});
    }
    return s;
}
struct Dated { int m0, d0, m1, d1; Story s; };
const std::vector<Dated>& dated() {
    static const std::vector<Dated> list = {
        {3, 29, 3, 30,
            story("FIFTH CHANNEL OPENS SUNDAY, SIX",
                {"Men with screwdrivers have been in", "nearly every front room in the city.", "",
                    "If yours has not come, look for snow", "on your video and ring Purbright,",
                    "960109. Not the big screw."})},
        {3, 31, 4, 6,
            story("FIVE CHANNELS, SAME SOFA",
                {"The fifth channel has opened. Four", "houses in ten cannot see it and say", "it is not very good.",
                    "", "", ""})},
        {3, 29, 4, 22,
            story("COMET STILL THERE", {"The comet is above the north-west", "after dark, over the gasworks end.", "",
                                           "It was last here 4,200 years ago and", "has not commented on the changes.",
                                           "Sky tonight: page 401."})},
        {5, 1, 5, 3,
            story(
                "GOVERNMENT CHANGES, BUSES DO NOT", {"The country has voted.", "", "The number 9 still leaves from the",
                                                        "wrong side of Station Parade.", "", ""})},
        {5, 6, 5, 7,
            story("SNOW. YES, REALLY.", {"It snowed today. Last week it was", "hot enough to burn a councillor.", "",
                                            "Gardeners are being comforted by", "other gardeners.", ""})},
        {5, 9, 6, 30,
            story("SCHOOL CONFISCATES FORTY EGGS",
                {"A drawer in the head teacher's", "office has begun to beep.", "",
                    "\"They have to be fed at eleven,\" he", "said. \"I have written it in the", "diary.\""})},
        {6, 1, 6, 30,
            story("JUNE CALLED OFF", {"The council has cancelled June.", "", "Those holding tickets for June may",
                                         "use them in August.", "", ""})},
        {8, 1, 8, 5,
            story("R IS FOR ROUNDABOUT", {"New cars have a new letter. Eleven", "of them met at the Dock Road",
                                             "roundabout to look at each other.", "", "", ""})},
        {8, 6, 8, 14,
            story("ICE CREAM VAN RESCUED", {"A van stopped on Bankside and was", "surrounded until it was empty.", "",
                                               "The driver is resting in the fridge.", "", ""})},
        {8, 31, 9, 6,
            story("PAGES ARE SHORT THIS WEEK",
                {"Ordinary pages will return on", "Sunday.", "", "The florist on Cheap Street is open", "late.", ""})},
        {9, 7, 9, 30,
            story("NEW FIFTY PENCE FITS FEWER THINGS",
                {"There are now two sizes of fifty", "pence. The telephone boxes are being", "told one at a time.", "",
                    "The old one may be spent until", "February."})},
        {9, 15, 9, 16,
            story("MOON TO RISE ALREADY EATEN",
                {"Tonight the moon comes out of the sea", "in the earth's shadow. It will look", "like a mistake.", "",
                    "It is not. Page 401.", ""})},
        {11, 4, 11, 5,
            story("LAST NIGHT FOR THE PENNY BANGER", {"After this year the small ones are", "against the law.", "",
                                                         "Dogs were asked and are in favour.", "", ""})},
        {11, 7, 11, 8,
            story("TELEVISION TO STOP FOR LAST TIME",
                {"Tonight's closedown is the last. From", "tomorrow there is always something", "on.", "",
                    "Stay up, or be told about it.", ""})},
        {12, 15, 12, 16,
            story("RIBS LEAVE BY BACK DOOR", {"From tomorrow the butcher may not sell", "you the bone.", "",
                                                 "He will sell you the beef and point", "at the bone.", ""})},
        {12, 24, 12, 25,
            story("WEATHERCOCK IN POND", {"The gale has put the Minster's", "weathercock in the Dean's pond.", "",
                                             "It is still pointing.", "", ""})},
        {12, 30, 12, 31,
            story("LAST MORSE AT MIDNIGHT",
                {"The coast station on Coastguard Road", "will say good night by hand.", "",
                    "Ships in harbour have been asked to", "answer in the only way they know.", ""})}};
    return list;
}
const std::vector<Story>& filler() {
    static const std::vector<Story> list = {
        story("MUSEUM WANTS A TUESDAY", {"The Toll House Museum has eleven", "coronation mugs and would like a bus",
                                            "ticket.", "", "Bring something ordinary, Thursday to", "Sunday. 960199."}),
        story("MINSTER ROOF: STILL UP", {"The roof fund has reached halfway,", "which is also where the roof has got",
                                            "to.", "", "The tower is 211 steps. The verger", "counts you back in."}),
        story("LIBRARY IS QUIET, SAYS LIBRARY", {"The City Library has had a quiet week", "and would like another.", "",
                                                    "The internet is on the second table.", "", ""}),
        story(
            "COUNCIL FINDS THIRD DRAWER", {"The planning office has found a third", "drawer. It contains a roundabout.",
                                              "", "Residents may object until Friday, or", "to it.", ""}),
        story("GLASS EYE: NO ONE HAS COME", {"It has been at the Lost Property", "Office since February and is said to",
                                                "watch the door.", "", "Station Parade 2. 960170. Page 110.", ""}),
        story("PIE WITHDRAWN", {"The pie at the Neptune has been", "withdrawn for its own safety.", "",
                                   "The fish is unaffected.", "", ""}),
        story("CLOCKS AGREE FOR A MOMENT",
            {"The clocks on the Minster, the Regent", "and the station agreed on Thursday", "for nearly a minute.", "",
                "A crowd gathered and was told to move", "along at different times."})};
    return list;
}
const char* const kClub[] = {
    "City Rovers", "Gasworks Ath", "Dock Wanderers", "Abbey Vale", "Ringway United", "Far Quay Rngrs"};
struct Ad { const char* l[5]; };
const Ad kAds[] = {
    {{"TROMBONE. No slide. Would suit", "somebody patient. " WHT "960188", "", "", ""}},
    {{"WANTED. The other shoe. Left at the", "Regent, row F. Station Parade 2.", "", "", ""}},
    {{"ROOM TO LET, Bankside 31. View of", "river. View of landlady. " WHT "960114", "", "", ""}},
    {{"VIDEO TUNED WHILE YOU WAIT. You will", "wait. Cheap Street 14. " WHT "960109", "", "", ""}},
    {{"LOST. Tape, no label, side two private.", "Reward. Ask for nobody. Derek.", "", "", ""}},
    {{"PIANO, upright, was not always.", "Buyer to collect from third floor.", "Alma Street 9.", "", ""}},
    {{"LADY will answer telephones for those", "who would rather not. " WHT "960163" YEL "until 9.", "", "", ""}},
    {{"FREE to good home: opinions. Mr Finch,", "Prospect Road 8. Ring first. " WHT "960188", "", "", ""}},
    {{"WEDDING DRESS, worn once, by mistake.", "", "", "", ""}},
    {{"MAN WITH VAN seeks van.", "", "", "", ""}},
    {{"BRASS BAND requires a room with thick", "walls. All districts. Urgent.", "", "", ""}},
    {{"GHOST TOURS suspended owing to", "complaint from ghost.", "", "", ""}}};
constexpr int kAdCount = int(sizeof kAds / sizeof *kAds);
}

Story headline(const Exchange& x, int i, bool aloud) {
    // What happened today, newest first; then the calendar; then what there always is.
    const int now = x.now.stamp(), day = x.now.day % 365;
    const bool still = day >= 242 && day <= 248;
    if (fame::Item n; !still && fame::news(day, float(x.now.second / 3600), fame::OnText, 0, n) && i-- == 0) {
        Story s;                                             // TITLE / line / line
        int line = -1;
        size_t at = 0;
        for (size_t k = 0; line < 6 && at <= n.en.size(); at = k + 3) {
            k = n.en.find(L" / ", at);
            const std::wstring part = n.en.substr(at, k == std::wstring::npos ? k : k - at);
            const std::string t = fame::ascii(part);
            (line < 0 ? s.title : s.body[line]) = t == " " || t == "/" ? "" : t;
            ++line;
            if (k == std::wstring::npos) break;
        }
        return s;
    }
    if (!still)
        for (const auto& h : x.s.event)
            if (h.what && now >= h.when && now - h.when < 1440 && i-- == 0) return of_event(x, h, aloud);
    for (const Dated& d : dated())
        if (day >= almanac::day_of(d.m0, d.d0) && day <= almanac::day_of(d.m1, d.d1) && i-- == 0) return d.s;
    const auto& l = filler();
    return l[(mix(uint32_t(day)) + size_t(i)) % l.size()];
}
std::string tv_line(const Exchange& x, int channel, int i) {
    if (fame::Item n; (channel == 1 || channel == 3) && fame::news(x.now.day % 365, float(x.now.second / 3600), fame::OnSet, unsigned(i), n)) return fame::ascii(n.en);
    if (channel == 1 || channel == 3) {
        const Story s = headline(x, i / 3 % 4, true);
        std::string t;
        if (i % 3 == 0) {
            t = s.title;
            for (size_t k = 1; k < t.size(); ++k)
                if (t[k] >= 'A' && t[k] <= 'Z') t[k] += 32;
            return t + ".";
        }
        for (int k = (i % 3 - 1) * 3; k < i % 3 * 3; ++k)
            if (!s.body[k].empty()) t += (t.empty() ? "" : " ") + s.body[k];
        return t.empty() ? "And now the weather." : t;
    }
    if (channel == 2) {
        static const char* const l[] = {"Lusk. Lusk again. Oh, he's given it to the referee.",
            "And that is a throw to nobody.", "They've been level since Christmas, these two.",
            "He'll feel that tomorrow. I felt it here.", "Corner. The band has started. Nobody asked it to.",
            "It's in the river. They'll want that back.", "And still nil nil, and it could have been fewer."};
        return l[mix(uint32_t(i)) % 7];
    }
    if (channel == 5) {
        static const char* const l[] = {"Is it the lamp? Is it the lamp? It's the lamp!",
            "Give them a hand. No, the other hand.", "You've won the kettle. You could have had the boat.",
            "Five! Four! Four! Four!"};
        return l[mix(uint32_t(i)) % 4];
    }
    return "";
}

exchange::Voice tv_voice(int channel) {
    return channel == 1   ? exchange::Voice{112, 1.06f, 1.12f, 1}
           : channel == 2 ? exchange::Voice{138, 1.02f, 1.25f, 1.1f}
           : channel == 3 ? exchange::Voice{198, .96f, 1.12f, 1}
                          : exchange::Voice{152, 1.f, 1.35f, 1.2f};
}

int subpages(const Exchange& x, int p) {
    switch (p) {
    case 100:
    case 101:
    case 102:
    case 103:
    case 104:
    case 105:
    case 110:
    case 200:
    case 300:
    case 301:
    case 400:
    case 401:
    case 410:
    case 500:
    case 555:
    case 600:
    case 888: return 1;
    case 120: return 2;
    case 407: return 3;
    case 700: return 4;
    case 777: return x.has(Flag::P777) ? 1 : 0;
    default: return 0;
    }
}
Grid compose(const Exchange& x, int page, int sub) {
    Grid g;
    memset(&g, ' ', sizeof g);
    Pen p{g};
    const auto date = almanac::date(x.now.day);
    const int day = x.now.day % 365, minute = int(x.now.second / 60);
    const auto of = [&](int n) { if (subpages(x, page) > 1) p.at(1, 35, f(WHT "%d/%d", n + 1, subpages(x, page))); };
    switch (page) {
    case 100: {
        p.title("MERETEXT", 6, 4);
        for (int i = 0; i < 4; ++i)
            p.at(5 + i, 0, f("%s%-34.34s" WHT "%d", i ? CYN : YEL, headline(x, i).title.c_str(), 102 + i));
        p.rule(9, 4);
        p.lines(10, WHT,
            {"NEWS IN DEPTH ... 101  MONEY ..... 200", "LOST & FOUND .... 110  SPORT ..... 300",
                "LETTERS ......... 120  LEAGUE .... 301", "", "WEATHER ......... 400  THE REGENT  500",
                "THE SKY TONIGHT . 401  A QUIZ .... 555", "THE FERRY ....... 407  TELEVISION  600",
                "THE ROADS ....... 410  SMALL ADS . 700"});
        p.rule(18, 4);
        p.at(19, 0, YEL "Subtitles for whatever is on" WHT "888");
        const int up = x.sunset();
        p.at(21, 0,
            f(GRN "Sun goes in at %d:%02d. %s", up / 60 - 12, up % 60,
                x.air.rain > .1f   ? "It is raining."
                : x.air.snow > .1f ? "It is snowing."
                                   : "It is dry."));
        p.at(22, 0, MAG "Type the number. Wait. It's coming.");
        p.foot("News      ", "Ferry    ", "Weather  ", "Ads");
        break;
    }
    case 101: {
        p.title("TODAY", 3, 1);
        for (int i = 0; i < 4; ++i) {
            const Story s = headline(x, i);
            p.at(6 + i * 4, 0, f("%s%-34.34s" WHT "%d", i ? CYN : TALL YEL, s.title.c_str(), 102 + i));
            if (i) p.at(7 + i * 4, 0, WHT + s.body[0]);
            else p.at(8, 0, WHT + s.body[0]);
        }
        p.foot("First    ", "Lost    ", "Ferry    ", "Index");
        break;
    }
    case 102: case 103: case 104: case 105: {
        const Story s = headline(x, page - 102);
        p.at(1, 0, BLU NEWBG YEL "KINGSMERE TODAY");
        p.at(3, 0, TALL YEL + s.title);
        for (int i = 0; i < 6; ++i) if (!s.body[i].empty()) p.at(6 + i, 0, (i < 2 ? WHT : CYN) + s.body[i]);
        p.rule(14, 4);
        const Story n = headline(x, (page - 101) % 4);
        p.at(16, 0, GRN "Next: " + n.title.substr(0, 27) + WHT + std::to_string(page == 105 ? 102 : page + 1));
        p.at(20, 0, MAG "Written by whoever was nearest.");
        p.foot("Next      ", "Today    ", "Weather  ", "Index");
        break;
    }
    case 110: {
        p.title("LOST & FOUND", 2, 2);
        p.at(6, 0, WHT "Station Parade 2. Weekdays 9 to 5,");
        p.at(7, 0, WHT "closed for lunch, which we have found.");
        for (int i = 0; i < 6; ++i) {
            std::string t = x.lost(i, false, nullptr);
            t[0] = char(toupper(t[0]));
            p.at(9 + i, 0, f("%s%2d %s", i % 2 ? CYN : YEL, 418 + (day * 7 + i * 13) % 500, t.c_str()));
        }
        p.at(16, 0, MAG "One umbrella (black)");
        p.at(17, 0, MAG "One umbrella (also black)");
        if (const auto* h = x.latest(Event::Found))
            p.at(19, 0,
                h->b == 1 ? GRN "Claimed today: one cassette, no label." : GRN "Claimed: a telephone card. Not ours.");
        p.at(21, 0, WHT "If it's yours, describe it: " YEL "960170");
        p.foot("Ads      ", "Letters  ", "Today    ", "Index");
        break;
    }
    case 120: {
        p.title("LETTERS", 5, 5);
        of(sub);
        static const char* const l[4][7] = {{"Sir, The wait for page 407 is longer", "than the wait for the boat.", "",
                                                "R. Chandler, Hawser Street", "", "", ""},
            {"Dear Meretext, Is there a page about", "swans? There ought to be. I would",
                "read it and then write to you about", "it.", "", "E. Bream, Tern Street", ""},
            {"Sir, My neighbour's video now sits on", "the fifth channel and mine sits on my",
                "neighbour's. We both watched his", "holiday.", "", "Name and holiday supplied", ""},
            {"Dear all, Thank you for the letter you", "printed saying thank you. This one is",
                "to thank you for that.", "", "A. Finch, Prospect Road", "", ""}};
        const char* const* a = l[(day + sub) % 4];
        for (int i = 0; i < 7; ++i) if (*a[i]) p.at(7 + i, 0, std::string(i == 0 ? YEL : WHT) + a[i]);
        p.at(17, 0, CYN "Letters should be short. This is about");
        p.at(18, 0, CYN "as long as we have.");
        p.foot("Ads      ", "Lost     ", "Today    ", "Index");
        break;
    }
    case 200: {
        p.title("MONEY", 2, 3);
        static const float four[12] = {65.5f, 65.f, 64.2f, 64.6f, 65.f, 65.4f, 68.2f, 69.2f, 70.3f, 70.f, 69.7f, 69.3f},
                           un[12] = {61.1f, 60.f, 59.f, 59.3f, 59.6f, 59.9f, 62.7f, 63.7f, 64.7f, 64.3f, 63.9f, 63.5f};
        const int m = date.month - 1;
        p.at(6, 0, YEL "Petrol, a litre, in the usual places");
        p.at(7, 0, f(WHT "  Four star, leaded   " CYN "%.1fp", four[m]));
        p.at(8, 0, f(WHT "  Unleaded            " CYN "%.1fp", un[m]));
        p.at(10, 0, YEL "A pint" WHT "  bitter 1.63  lager 1.81");
        p.at(11, 0, YEL "A loaf" WHT "  52p, sliced");
        p.at(12, 0, YEL "A call" WHT "  10p, at least, from a box");
        p.at(14, 0, day < 243 ? CYN "In September the fifty pence gets" : CYN "Your fifty pence now comes in two");
        p.at(15, 0, day < 243 ? CYN "smaller. Its value is not affected," : CYN "sizes. Both are worth the same,");
        p.at(16, 0, day < 243 ? CYN "only its feelings." : CYN "whatever the big one tells you.");
        if(const int n=account::money();n>=0)p.at(19, 0, f(GRN "You have " WHT "%d.%02d" GRN " pounds", n/100,n%100));
        p.at(20, 0, GRN "We don't know how we know that.");
        p.foot("Sport    ", "Ferry    ", "Today    ", "Index");
        break;
    }
    case 300: {
        p.title("SPORT", 1, 7);
        const uint32_t r = mix(uint32_t(day / 7) * 77u + 5u);
        p.at(6, 0, YEL "Kingsmere & District, last Saturday");
        for (int i = 0; i < 3; ++i) {
            const int a = int((i * 2 + r) % 6), b = int((i * 2 + 1 + r) % 6), ga = int(mix(r + unsigned(i)) % 3),
                      gb = int(mix(r + unsigned(i) * 9u) % 3);
            p.at(8 + i, 0, f(WHT "%-15s" CYN "%d  %d " WHT "%s", kClub[a], ga, gb, kClub[b]));
        }
        p.at(12, 0, MAG "Abandoned: ball in harbour.");
        p.at(14, 0, YEL "Bowls" WHT "  Abbey Meadows. Still going on.");
        p.at(15, 0, YEL "Darts" WHT "  Three Cormorants 501, wall 14");
        p.at(17, 0, CYN "The Town have not won away since the");
        p.at(18, 0, CYN "away was moved.");
        p.foot("League   ", "Roads    ", "Today    ", "Index");
        break;
    }
    case 301: {
        p.title("LEAGUE", 1, 7);
        p.at(6, 0, YEL "                  P  W  D  L  Pts");
        std::vector<std::pair<int, int>> t;
        for (int i = 0; i < 6; ++i)
            t.push_back({-int(mix(unsigned(i) * 31u + uint32_t(day / 7)) % 30) - 10 + (i == 0 ? 6 : 0), i});
        std::sort(t.begin(), t.end());
        for (int i = 0; i < 6; ++i) {
            const int pts = -t[i].first, w = pts / 3 - pts / 9, d = pts - w * 3, n = 28;
            p.at(8 + i, 0,
                f("%s%-16s%2d %2d %2d %2d  %2d", t[i].second ? WHT : GRN, kClub[t[i].second], n, w, d,
                    (std::max)(0, n - w - d), pts));
        }
        p.at(16, 0, CYN "Goal difference has been put away until");
        p.at(17, 0, CYN "somebody asks for it.");
        p.foot("Sport    ", "Roads    ", "Today    ", "Index");
        break;
    }
    case 400: {
        p.title("WEATHER", 6, 4);
        // The coast from above, in blocks: land to the north, a river, the sea.
        for (int r = 0; r < 14; ++r) {
            g.c[6 + r][20] = 0x12;                               // green blocks
            for (int c = 21; c < kCols; ++c) {
                int b = 0;
                for (int k = 0; k < 6; ++k) {
                    const float u = float((c - 21) * 2 + k % 2), v = float(r * 3 + k / 2);
                    const float shore = 27.f + 5.f * std::sin(u * .21f) + 3.f * std::sin(u * .53f + 1.f);
                    const bool river = std::fabs(u - 16.f - 3.f * std::sin(v * .3f)) < 1.1f + v * .04f;
                    if (v < shore && !river) b |= 1 << k;
                }
                p.mosaic(6 + r, c, b);
            }
        }
        static const int warm[12] = {5, 7, 8, 9, 11, 14, 16, 18, 17, 15, 12, 9};             // the water's
        const int t = int(std::lround(x.air.warm));
        const bool snow = x.air.snow > .1f, rain = x.air.rain > .1f;
        const std::string sky = snow   ? "SNOW"
                                : rain ? (x.air.rain > .6f ? "HEAVY RAIN" : "RAIN")
                                : x.now.hour() >= 7 && x.now.second / 60 < x.sunset() && x.air.fog < .3f && x.air.cloud < .6f ? "FINE"
                                : x.air.fog >= .3f ? "FOG" : x.air.cloud >= .6f ? "DULL" : "CLEAR";
        p.at(6, 0, YEL "Now:" WHT + sky);
        p.at(8, 0, f(YEL "In town" WHT "%d C", snow ? (std::min)(t, 1) : t));
        p.at(9, 0,
            f(YEL "In water" WHT "%d C", warm[date.month - 1]));
        p.at(11, 0, f(YEL "Ground" WHT "%s", x.air.cover > .3f ? "white" : x.air.wet > .3f ? "wet" : "dry"));
        p.at(13, 0, f(YEL "Sun in" WHT "%d:%02d", x.sunset() / 60, x.sunset() % 60));
        static const char* const force[] = {"calm", "breeze", "fresh", "strong", "GALE", "STORM"};
        p.at(14, 0, f(YEL "Wind  " WHT "%s", force[(std::min)(5, int(x.air.wind * 6.2f))]));
        // Tomorrow, as tomorrow will be: this set gets its weather from the right place.
        const year::Word w = year::word_of(day + 1);
        p.at(16, 0, CYN "Tomorrow:");
        p.at(17, 0, f(CYN "%s", w.wind >= 8 ? "stay in. Gales." : w.mark == 'F' ? "fog at first." : w.sky == 'S' ? "snow." : w.sky == 'w' ? "snow showers." : w.sky == 'L' ? "ice."
                                : w.sky == 'R' ? "rain. All of it." : w.sky == 'r' ? "rain." : w.sky == 't' || w.sky == 'h' ? "thunder." : w.sky == 's' ? "showers."
                                : w.sky == 'm' ? "rain, then not." : w.sky == 'e' ? "dry till tea." : w.sky == 'd' ? "damp." : w.sky == 'o' ? "grey."
                                : w.warm >= 9 ? "far too hot." : w.warm >= 6 ? "sun!" : "bright, cold."));
        p.at(20, 0, rain ? MAG "Take something. Leave it on a train." : MAG "Take a coat. You won't need it if you");
        if (!rain) p.at(21, 0, MAG "take it.");
        p.at(22, 0, GRN "Spoken weather, Cdr Hallett: " YEL "960104");
        p.foot("Sky       ", "Ferry    ", "Roads    ", "Index");
        break;
    }
    case 401: {
        p.title("THE SKY", 5, 4);
        const double jd = almanac::julian(day, (std::max)(20., x.sunset() / 60. + 1.6));
        const double lit = almanac::moon_lit(jd);
        p.at(6, 0, f(YEL "Sun sets" WHT "%d:%02d", x.sunset() / 60, x.sunset() % 60));
        p.at(7, 0,
            f(YEL "Moon    " WHT "%d%% lit, %s", int(lit * 100 + .5),
                almanac::moon_lit(jd + .5) > lit ? "filling" : "emptying"));
        // The moon itself, as it hangs there.
        const bool more = almanac::moon_lit(jd + .5) > lit;
        for (int r = 0; r < 5; ++r) {
            g.c[6 + r][27] = 0x17;
            for (int c = 28; c < 38; ++c) {
                int b = 0;
                for (int k = 0; k < 6; ++k) {
                    const double u = ((c - 28) * 2 + k % 2 - 9.5) / 8., v = (r * 3 + k / 2 - 7.) / 7.;
                    if (u * u + v * v < 1) {
                        const double edge = std::sqrt(1 - v * v) * (1 - 2 * lit);
                        if (more ? u > edge : -u > edge) b |= 1 << k;
                    }
                }
                p.mosaic(6 + r, c, b);
            }
        }
        const auto e = almanac::eclipse(almanac::julian(day, 20.0));
        if (day == almanac::day_of(9, 16)) {
            p.at(9, 0, RED FLA "Total eclipse" STE);
            p.at(10, 0, WHT "19:16 to 20:17,");
            p.at(11, 0, WHT "out of the sea");
        } else if (e.off < e.shadow + 1 && day == almanac::day_of(3, 23)) p.at(9, 0, RED "Eclipse 4:39 am");
        const auto c = almanac::look(almanac::comet(jd).at, jd);
        const double mag = almanac::comet_magnitude(jd);
        if (mag < 3.5 && c.el > .05) {
            p.at(13, 0, f(YEL "Comet" WHT "north-west, %d degrees up", int(c.el / almanac::kDeg + .5)));
            p.at(14, 0, f(WHT "      brightness %.1f. No glass needed.", mag));
        } else p.at(13, 0, YEL "Comet" WHT "not tonight. It has other people.");
        p.at(16, 0,
            x.air.rain > .1f ? CYN "Cloud. It is all still up there." : CYN "Clear enough. Turn this off and go out.");
        p.at(18, 0, GRN "Dr Quill, Observatory Road 3, answers");
        p.at(19, 0, GRN "questions after dark: " YEL "960175");
        p.foot("Weather  ", "Ferry    ", "Today    ", "Index");
        break;
    }
    case 407: {
        p.title("THE FERRY", 6, 6);
        of(sub);
        const auto l = x.sailings();
        if (sub < 2) {
            p.at(6, 0, YEL "Lady Constance, from Old Bridge steps");
            for (int i = 0; i < 5 && sub * 5 + i < int(l.size()); ++i)
                p.at(8 + i * 2, 0, ferry_line(l[size_t(sub * 5 + i)]));
            p.at(19, 0, f(CYN "It is %02d%02d. " MAG "More on the next page,", minute / 60, minute % 60));
            p.at(20, 0, MAG "which will be along.");
        } else {
            p.lines(6, WHT,
                {"Fares: 60p, dogs 30p, opinions free.", "", "The boat has room for 48. It has once",
                    "carried 61 and a piano, and would", "prefer not to talk about it.", "",
                    "Passengers are asked not to help."});
            p.at(15, 0, YEL "Last boat back from St Orrin: 2235");
            p.at(17, 0, CYN "If you miss it, St Orrin has a chair.");
            p.at(19, 0, GRN "Harbour Office, recorded: " YEL "960101");
        }
        p.foot("Weather  ", "Roads    ", "Today    ", "Index");
        break;
    }
    case 410: {
        p.title("THE ROADS", 3, 1);
        int row = 6;
        for (const auto& h : x.s.event) {
            if ((h.what != uint8_t(Event::Crash) && h.what != uint8_t(Event::Knock) &&
                    h.what != uint8_t(Event::Speeding)) ||
                x.now.stamp() - h.when > 720 || row > 12)
                continue;
            p.at(row, 0,
                f(RED "%02d%02d" YEL "%s", h.when / 60 % 24, h.when % 60,
                    *x.street(h.a) ? x.street(h.a) : "Riverside"));
            p.at(row + 1, 0,
                h.what == uint8_t(Event::Crash)   ? WHT "     a car, a lamp post, words"
                : h.what == uint8_t(Event::Knock) ? WHT "     a bin in the wrong lane"
                                                  : WHT "     something went past");
            row += 2;
        }
        const int hr = x.now.hour();
        const bool rush = (hr >= 7 && hr < 9) || (hr >= 16 && hr < 18);
        p.at(row, 0, YEL "Ringway" WHT); p.at(row, 14, rush ? RED "slow, both ways" : GRN "moving");
        p.at(row + 1, 0, YEL "Old Bridge" WHT); p.at(row + 1, 14, CYN "one at a time, as built");
        p.at(row + 2, 0, YEL "Dock Road" WHT); p.at(row + 2, 14, rush ? RED "lorries, thinking" : GRN "clear");
        p.at(row + 3, 0, YEL "Station Pde" WHT); p.at(row + 3, 14, CYN "taxis, five minutes");
        p.at(row + 5, 0, MAG "Bus 9 now stops where it used to not.");
        p.foot("Weather  ", "Ferry    ", "Today    ", "Index");
        break;
    }
    case 500: {
        p.title("THE REGENT", 5, 3);
        static const char* const film[] = {"The Man Who Mended Fog", "A Wedding at the Wrong Hotel", "Low Tide Two",
            "The Lighthouse Keeper's Other Wife", "Dinner With the Landslides", "Rain: The Motion Picture",
            "Volcano in a Teacup", "The Last Deckchair", "Somebody Else's Brass Band", "The Quiet Accountant",
            "Fireworks Are Not Toys", "Santa's Solicitor"};
        p.at(6, 0, WHT "Victoria Street. All week:");
        p.at(8, 0, TALL YEL + std::string(film[date.month - 1]));
        p.at(11, 0, CYN "2.00  5.00  8.00   104 minutes");
        p.at(13, 0, WHT "\"I stayed to the end\"" CYN "Meretext");
        p.at(14, 0, WHT "\"There is an end\"" CYN "The Verger");
        p.at(17, 0, MAG "The seats are from 1936. Bring a");
        p.at(18, 0, MAG "cushion, or somebody soft.");
        p.at(20, 0, GRN "Recorded programme: " YEL "960433");
        p.foot("Quiz     ", "TV       ", "Ads      ", "Index");
        break;
    }
    case 555: {
        p.title("A QUIZ", 3, 5);
        static const char* const q[][5] = {{"How many steps has the Minster tower?", "101", "211", "None, it is a lift",
                                               "211. The verger counts them."},
            {"What does the number 1471 tell you?", "The time", "Who rang last", "Your fortune",
                "Who rang last. Press 3."},
            {"Which key turns a loose cassette?", "The house key", "A pencil", "C sharp", "A pencil. Six turns."},
            {"How long is a taxi to Dock Road?", "Five minutes", "Five minutes", "Five minutes", "Yes."},
            {"What is behind the directory?", "Nothing", "The wall", "Look", "It depends on the box."}};
        const auto& a = q[(day + minute / 30) % 5];
        p.at(6, 0, WHT + std::string(a[0]));
        p.at(9, 0, RED "Red" WHT "    " + std::string(a[1]));
        p.at(11, 0, GRN "Green" WHT "  " + std::string(a[2]));
        p.at(13, 0, YEL "Yellow" WHT " " + std::string(a[3]));
        p.at(16, 0, CYN "Press REVEAL when you give up:");
        p.at(18, 0, HIDE MAG "  " + std::string(a[4]));
        p.at(21, 0, CYN "New question every half an hour.");
        p.foot("Red      ", "Green    ", "Yellow   ", "Index");
        break;
    }
    case 600: {
        p.title("TONIGHT", 4, 6);
        p.at(5, 0, YEL "ONE" WHT "   6.00 News, and what it was about");
        p.at(6, 0, WHT "      7.30 The Harbourmaster's Niece");
        p.at(7, 0, day <= 311 ? WHT "     12.40 Close. Clock. Dot." : WHT "     12.40 More");
        p.at(9, 0, YEL "TWO" WHT "   6.00 Football, bowls, football");
        p.at(10, 0, WHT "      9.00 A Man Restores a Gate");
        p.at(12, 0, YEL "THREE" WHT " 7.00 Pies of the Realm");
        p.at(13, 0, WHT "      9.30 Film: Low Tide");
        p.at(15, 0, YEL "FOUR" WHT "  8.00 The Sea, live, off the pier");
        p.at(17, 0, day < 88 ? MAG "FIVE  from Sunday at six, if tuned" : YEL "FIVE" WHT "  6.00 Is It the Lamp?");
        if (day >= 88) p.at(18, 0, WHT "      6.30 Is It the Lamp? Again");
        p.at(21, 0, CYN "Subtitles where we could spell:" WHT "888");
        p.foot("Regent   ", "Quiz     ", "Ads      ", "Index");
        break;
    }
    case 700: {
        p.title("SMALL ADS", 2, 3);
        of(sub);
        for (int i = 0; i < 3; ++i) {
            const Ad& a = kAds[(sub * 3 + i + day * 5) % kAdCount];
            for (int k = 0; k < 4; ++k)
                if (a.l[k][0]) p.at(6 + i * 5 + k, 0, std::string(i % 2 ? CYN : YEL) + a.l[k]);
        }
        p.at(21, 0, WHT "To place an ad, know somebody.");
        p.foot("Lost     ", "Letters  ", "Today    ", "Index");
        break;
    }
    case 777: {
        p.at(4, 0, MAG "This page is not here.");
        p.at(7, 0, WHT "You left a tape behind a telephone");
        p.at(8, 0, WHT "directory and the whole town heard you");
        p.at(9, 0, WHT "not quite pressing pause.");
        p.at(12, 0, CYN "We leave things too.");
        p.at(15, 0, TALL YEL + upper(x.box_street(x.card_box())));
        p.at(18, 0, WHT "Same place on the shelf.");
        p.at(22, 0, HIDE GRN "Look after it. They only made one.");
        break;
    }
    case 888: break;                                         // (boxed, over the picture: Set::paint)
    default: break;
    }
    return g;
}

int slot_page(const Exchange&, int slot) {
    static const int kept[] = {
        101, 102, 103, 104, 105, 110, 120, 200, 300, 301, 400, 401, 407, 410, 500, 555, 600, 700, 777, 888};
    // The round in order: ours about where they belong, and between them numbers nobody has written yet. The front page
    // goes out four times.
    static int round[kSlots];
    if (!round[0]) {
        for (int i = 0; i < kSlots; ++i) round[i] = i % 100 == 0 ? 100 : 100 + i * 2 + (i * 7 % 2);
        for (int k : kept) {
            int at = (k - 100) / 2;
            const auto ours = [&](int i) {
                return round[i] == 100 || std::find(std::begin(kept), std::end(kept), round[i]) != std::end(kept);
            };
            while (at < kSlots - 1 && ours(at) && round[at] != k) ++at;
            round[at] = k;
        }
    }
    return round[((slot % kSlots) + kSlots) % kSlots];
}

// ---------------------------------------------------------------------------------------------------- the set
void Set::ask(int page) { page_ = page; waiting_ = true; hold_ = false; reveal_ = false; want_sub_ = 0; age_ = 0; }
void Set::cassette(int f) {
    if (f == film) return;
    film = f; film_at = 0;
    if (f < 0 && channel == kVideo) channel = 1;
}
void Set::press(char k) {
    clicks += k;
    if (k == 'p') { on = !on; mode_ = Picture; typed_.clear(); return; }
    if (!on) { on = true; return; }
    if (k == '+' || k == '-') {
        const int n = film >= 0 ? kVideo : 5;
        channel = (channel + (k == '+' ? 0 : n - 2)) % n + 1;
        if (mode_ != Picture) { mode_ = Picture; }
        return;
    }
    if (k == 't') {
        if (mode_ == Picture) {
            mode_ = Text;
            if (!shown_) ask(100);
        } else mode_ = Picture;
        typed_.clear();
        return;
    }
    if (mode_ == Picture) {
        if (k >= '1' && k <= '5') channel = k - '0';
        else if ((k == '0' || k == '6') && film >= 0) { if (channel == kVideo) film_at = 0; channel = kVideo; }        // again: from the beginning
        return;
    }
    if (k >= '0' && k <= '9') {
        if (typed_.empty() && (k == '0' || k == '9')) return;
        typed_ += k;
        typed_age_ = 0;
        if (typed_.size() == 3) { ask(atoi(typed_.c_str())); typed_.clear(); }
        return;
    }
    if (k == 'h') { hold_ = !hold_; return; }
    if (k == 'r') { reveal_ = !reveal_; return; }
    if (k == 's') { size_ = (size_ + 1) % 3; return; }
    if (k == 'm') { mode_ = mode_ == Mix ? Text : Mix; return; }
    static const struct { int p[4]; int to[4];
    } fast[] = {{{100, 100, 100, 100}, {101, 407, 400, 700}}, {{101, 101, 101, 101}, {102, 110, 407, 100}},
        {{102, 103, 104, 105}, {0, 101, 400, 100}}, {{110, 110, 110, 110}, {700, 120, 101, 100}},
        {{120, 120, 120, 120}, {700, 110, 101, 100}}, {{200, 200, 200, 200}, {300, 407, 101, 100}},
        {{300, 300, 300, 300}, {301, 410, 101, 100}}, {{301, 301, 301, 301}, {300, 410, 101, 100}},
        {{400, 400, 400, 400}, {401, 407, 410, 100}}, {{401, 401, 401, 401}, {400, 407, 101, 100}},
        {{407, 407, 407, 407}, {400, 410, 101, 100}}, {{410, 410, 410, 410}, {400, 407, 101, 100}},
        {{500, 500, 500, 500}, {555, 600, 700, 100}}, {{555, 555, 555, 555}, {-1, -1, -1, 100}},
        {{600, 600, 600, 600}, {500, 555, 700, 100}}, {{700, 700, 700, 700}, {110, 120, 101, 100}}};
    const char* c = strchr("RGYB", k);
    if (!c || !k) return;
    for (const auto& q : fast) for (int a : q.p) if (a == shown_) {
        int to = q.to[c - "RGYB"];
        if (to == 0) to = shown_ == 105 ? 102 : shown_ + 1;
        if (to < 0) reveal_ = true; else ask(to);
        return;
    }
}
bool Set::snow(const Exchange& x) const {
    return channel == 5 && (x.now.day % 365 < 88 || (x.now.day % 365 == 88 && x.now.hour() < 18));
}
bool Set::closed(const Exchange& x) const {
    const int m = int(x.now.second / 60);
    return channel != 4 && channel != kVideo && x.now.day % 365 <= 312 && m >= 45 && m < 345 && channel != 5;
}
std::string Set::saying(const Exchange& x) const {
    if (!on || snow(x) || closed(x) || channel == 4 || channel == kVideo) return "";
    // Two minutes at a time, from the first headline on: a sentence, a breath, the next one. What does not fit any more is not begun.
    constexpr double kRound = 120, kBreath = .7;
    const double at = std::fmod(clock_, kRound);
    const exchange::Voice v = tv_voice(channel);
    double t = .4;
    for (int i = int(clock_ / kRound) * 36, end = i + 36; i < end && t <= at; ++i) {
        const std::string s = tv_line(x, channel, i);
        const double n = exchange::seconds_of(v, std::wstring(s.begin(), s.end()));
        if (t + n > kRound - .3) break;
        if (at < t + n) return s;
        t += n + kBreath;
    }
    return "";
}
void Set::tick(const Exchange& x, double dt) {
    const double before = clock_;
    clock_ += dt; age_ += dt; typed_age_ += dt; shown_age_ += dt; dwell_ += dt;
    if (on && video()) film_at += dt;
    if (!typed_.empty() && typed_age_ > 5) typed_.clear();
    if (!on || mode_ == Picture) return;
    // Every slot that went by since the last look.
    const int from = int(before * kPagesASecond), to = int(clock_ * kPagesASecond);
    const int n = subpages(x, page_);
    if (n && !hold_ && age_ > .12) for (int s = from + 1; s <= to; ++s) {
        if (slot_page(x, s) != page_) continue;
        // A round carries one subpage; the next one comes after a while. Whoever asked waits for whichever that is.
        const int now = n > 1 ? int(clock_ / 15.) % n : 0;
        if (waiting_ || now != sub_ || shown_ != page_ || dwell_ > 3) {
            if (waiting_ || shown_ != page_ || now != sub_) shown_age_ = 0;
            shown_ = page_; sub_ = now; waiting_ = false; dwell_ = 0;
            grid_ = compose(x, page_, now);
        }
    }
}
namespace {
const uint32_t kInk[8] = {
    0xFF000000u, 0xFF0000FFu, 0xFF00FF00u, 0xFF00FFFFu, 0xFFFF0000u, 0xFFFF00FFu, 0xFFFFFF00u, 0xFFFFFFFFu};
// A letter with half dots where two dots touch at a corner, as the chip of the time rounded them.
bool dot(int ch, int px, int py) {                           // px 0..11, py 0..19 within the cell
    const int x = px / 2, y = py / 2, sx = px % 2, sy = py % 2;
    const auto on = [&](int i, int j) {
        return i >= 0 && i < 5 && j >= 0 && j < 9 && (kGlyph[ch - 32][j] >> (4 - i) & 1);
    };
    const int i = x, j = y - 1;
    if (on(i, j)) return true;
    const int dx = sx ? 1 : -1, dy = sy ? 1 : -1;
    return on(i + dx, j) && on(i, j + dy) && !on(i + dx, j + dy);
}
void row(const uint8_t* c, int y, bool tall_row, uint32_t* out, bool flash_on, bool reveal, bool mix_in,
    const uint32_t* under, bool box_only) {
    int ink = 7, back = 0, held = ' ';
    bool blocks = false, flash = false, tall = false, hide = false, apart = false, hold = false, boxed = false;
    (void)tall_row;
    for (int k = 0; k < kCols; ++k) {
        const int ch = c[k] & 127;
        int show = ch;
        if (ch < 32) {
            if (ch == 9) flash = false;
            if (ch == 12) tall = false;
            if (ch == 24) hide = true;
            if (ch == 25) apart = false;
            if (ch == 26) apart = true;
            if (ch == 28) back = 0;
            if (ch == 29) back = ink;
            if (ch == 30) hold = true;
            show = hold && blocks ? held : ' ';
        } else if (blocks && (ch & 32)) held = ch;
        const bool gfx = blocks && (show & 32);
        const int bits = (show & 31) | (show & 64 ? 32 : 0);
        for (int py = 0; py < kCellH; ++py) {
            uint32_t* o = out + size_t(y + py) * kWide + size_t(k) * kCellW;
            const uint32_t* u = under ? under + size_t(y + py) * kWide + size_t(k) * kCellW : nullptr;
            const int sy = tall ? (tall_row ? 10 : 0) + py / 2 : (tall_row ? -1 : py);
            for (int px = 0; px < kCellW; ++px) {
                bool lit = false;
                if (show != ' ' && sy >= 0 && !(flash && !flash_on) && !(hide && !reveal)) {
                    if (gfx) {
                        const int cx = px / 6, cy = sy < 6 ? 0 : sy < 14 ? 1 : 2;
                        lit = bits >> (cy * 2 + cx) & 1;
                        if (apart && (px % 6 < 2 || sy == 5 || sy == 13 || sy > 17)) lit = false;
                    } else lit = dot(show, px, sy);
                }
                if (box_only && !boxed) { if (u) o[px] = u[px]; continue; }
                if (tall_row && !tall) { if (mix_in && u) o[px] = u[px]; else o[px] = kInk[back]; continue; }
                o[px] = lit ? kInk[ink] : mix_in && u && !back && !boxed ? u[px] : kInk[back];
            }
        }
        // Colours count from the next place on.
        if (ch >= 1 && ch <= 7) { ink = ch; blocks = false; hide = false; }
        if (ch >= 17 && ch <= 23) { ink = ch - 16; blocks = true; hide = false; }
        if (ch == 8) flash = true;
        if (ch == 13) tall = true;
        if (ch == 11) boxed = true;
        if (ch == 10) boxed = false;
        if (ch == 31) hold = false;
    }
}
}
void Set::paint(const Exchange& x, uint32_t* rgba) const {
    static thread_local std::vector<uint32_t> under;
    if (!on) { std::fill(rgba, rgba + size_t(kWide) * kHigh, 0xFF000000u); return; }
    const bool subs = mode_ != Picture && shown_ == 888;
    const bool see = mode_ == Picture || mode_ == Mix || subs;
    if (see) picture(x, *this, clock_, rgba);
    if (mode_ == Picture) return;
    const uint32_t* u = nullptr;
    if (see) { under.assign(rgba, rgba + size_t(kWide) * kHigh); u = under.data(); }
    Grid g = grid_;
    if (!shown_) memset(&g, ' ', sizeof g);
    // The header: eight places are the set's own, the rest came with the page; the last eight are the clock.
    char head[kCols + 9];
    const auto d = almanac::date(x.now.day);
    const int roll = waiting_ ? slot_page(x, int(clock_ * kPagesASecond)) : shown_;
    char mine[8];
    if (!typed_.empty()) {
        char t[4] = "---";
        memcpy(t, typed_.data(), typed_.size());
        snprintf(mine, sizeof mine, "P%s   ", t);
    } else snprintf(mine, sizeof mine, hold_ ? "HOLD   " : "P%d   ", page_);
    snprintf(head, sizeof head, "%-7.7s%cMERETEXT%c%3d%c%s %2d %s%c%02d:%02d/%02d", mine, waiting_ ? 2 : 3, 7, roll, 6,
        kDay[d.weekday], d.day, kMonth[d.month - 1], 3, x.now.hour(), x.now.minute(), int(x.now.second) % 60);
    for (int i = 0; i < kCols; ++i) g.c[0][i] = uint8_t(head[i] ? head[i] : ' ');
    if (subs) {
        memset(&g.c[1], ' ', sizeof g.c - kCols);
        std::string s = saying(x);
        // Two lines at the foot, in a box of their own.
        size_t cut = s.size() <= 34 ? s.size() : s.rfind(' ', 34);
        if (cut == std::string::npos) cut = 34;
        const std::string a = s.substr(0, cut), b = cut < s.size() ? s.substr(cut + 1, 34) : "";
        const auto put = [&](int r, const std::string& t) {
            if (t.empty()) return;
            const int at = (std::max)(0, (kCols - int(t.size()) - 3) / 2);
            g.c[r][at] = 11;
            g.c[r][at + 1] = 11;
            for (size_t i = 0; i < t.size() && at + 2 + int(i) < kCols; ++i) g.c[r][at + 2 + i] = uint8_t(t[i]);
            if (at + 2 + int(t.size()) < kCols) g.c[r][at + 2 + t.size()] = 10;
        };
        put(17, a); put(19, b);
    }
    const bool flash = std::fmod(clock_, 1.) < .75;
    // A page is drawn from the top, in about two pictures.
    const int upto = shown_age_ > .08 ? kRows : 1 + int(shown_age_ / .08 * 24);
    int out_row = 0;
    for (int r = 0; r < kRows; ++r) {
        int src = r;
        bool half = false;
        if (size_ && r) { src = 1 + (size_ == 1 ? 0 : 12) + (r - 1) / 2; half = true; }
        const uint8_t* c = g.c[(std::min)(src, kRows - 1)];
        if (r && src > upto) { static const uint8_t blank[kCols] = {}; c = blank; }
        if (!half) {
            const bool under_tall = r > 1 && memchr(g.c[r - 1], 13, kCols);    // the row below a tall one belongs to it
            row(under_tall ? g.c[r - 1] : c, out_row, under_tall, rgba, flash, reveal_, mode_ == Mix || subs, u,
                subs && r);
        } else {
            static thread_local std::vector<uint32_t> tmp;
            tmp.resize(size_t(kWide) * kCellH);
            row(c, 0, false, tmp.data(), flash, reveal_, false, nullptr, false);
            const int part = (r - 1) % 2 * 10;
            for (int py = 0; py < kCellH; ++py)
                memcpy(rgba + size_t(out_row + py) * kWide, tmp.data() + size_t(part + py / 2) * kWide, kWide * 4);
        }
        out_row += kCellH;
    }
    // Poor reception: a wrong letter here and there, mended when the page comes round again.
    if (quality < .97) {
        const double fail = (1 - quality) * (1 - quality) * .3;
        const uint32_t round = uint32_t(clock_ / 16.);
        uint8_t line[kCols];
        for (int r = 1; r < kRows; ++r)
            for (int k = 0; k < kCols; ++k)
                if ((mix(uint32_t(r * 64 + k) + round * 7919u + uint32_t(shown_) * 13u) & 0xFFFF) < fail * 65536) {
                    memset(line, ' ', sizeof line);
                    line[k] = uint8_t(33 + mix(uint32_t(r * 97 + k) + round) % 90);
                    for (int py = 0; py < kCellH; ++py)
                        for (int px = 0; px < kCellW; ++px)
                            rgba[size_t(r * kCellH + py) * kWide + size_t(k * kCellW + px)] = dot(line[k], px, py)
                                                                                                  ? 0xFFFFFFFFu
                                                                                                  : 0xFF000000u;
                }
    }
}

// ---------------------------------------------------------------------------------------------------- the programmes
const uint32_t* (*film_frame)(int, double, bool&) = nullptr;
void picture(const Exchange& x, const Set& s, double t, uint32_t* rgba) {
    bool over = true;
    if (s.video()) if (const uint32_t* const f = film_frame ? film_frame(s.film, s.film_at, over) : nullptr) {
        const auto mixed = [](uint32_t a, uint32_t b, uint32_t w, uint32_t dark) {       // w: of b, of 256; dark: what the line lets through
            uint32_t o = 0xFF000000u;
            for (int k = 0; k < 24; k += 8) o |= (((a >> k & 255) * (256 - w) + (b >> k & 255) * w) * dark >> 16) << k;
            return o;
        };
        // A rental tape: now and then a line of it slips, and the foot of the picture leans.
        const uint32_t beat = uint32_t(t * 12);
        for (int j = 0; j < kHigh; ++j) {
            const int row = j * 240 / kHigh;
            const int lean = j > kHigh - 14 ? (j - kHigh + 14) * 2 : (mix(beat * 131u + uint32_t(row)) & 1023) < 3 ? 9 : 0;
            for (int i = 0; i < kWide; ++i) {
                const int q = (std::max)(0, i - lean) * 320 * 256 / kWide, c = (std::min)(q >> 8, 318);
                rgba[size_t(j) * kWide + i] = mixed(f[row * 320 + c], f[row * 320 + c + 1], uint32_t(q & 255), j & 1 ? 222 : 256);
            }
        }
        return;
    }
    constexpr int W = kWide / 4, H = kHigh / 4;                 // painted small: a tube is soft
    static thread_local std::vector<uint32_t> small(size_t(W) * H);
    const auto rgb = [](float r, float g, float b) {
        const auto q = [](float v) { return uint32_t((std::min)(1.f, (std::max)(0.f, v)) * 255.f); };
        return 0xFF000000u | q(b) << 16 | q(g) << 8 | q(r);
    };
    const uint32_t frame = uint32_t(t * 25.);
    const auto each = [&](auto fn) {
        for (int j = 0; j < H; ++j)
            for (int i = 0; i < W; ++i) small[size_t(j) * W + i] = fn(float(i) / W, float(j) / H, i, j);
    };
    const auto text = [&](const char* p, int cx, int cy, uint32_t ink) {
        for (; *p; ++p, cx += 6)
            for (int j = 0; j < 9; ++j)
                for (int i = 0; i < 5; ++i)
                    if ((*p >= 32) && (kGlyph[*p - 32][j] >> (4 - i) & 1) && cx + i >= 0 && cx + i < W && cy + j >= 0 &&
                        cy + j < H)
                        small[size_t(cy + j) * W + cx + i] = ink;
    };
    if (s.video()) {                                             // no picture: the blue of the recorder itself
        each([&](float, float, int, int) { return rgb(.03f, .05f, .62f); });
        if (over) {
            char c[24];
            const int at = int(s.film_at);
            snprintf(c, sizeof c, "0:%02d:%02d", at / 60 % 60, at % 60);
            text("STOP", 8, 8, 0xFFFFFFFFu); text(c, W - 52, 8, 0xFFFFFFFFu);
        } else text("PLAY", 8, 8, 0xFFFFFFFFu);
    } else if (s.snow(x))
        each([&](float, float, int i, int j) {
            const float v = float(mix(uint32_t(i * 131 + j * 7919) ^ frame * 2654435u) & 255) / 255.f;
            return rgb(v, v, v);
        });
    else if (s.closed(x)) {
        const int m = int(x.now.second / 60);
        if (m < 52) {                                            // the clock, and then the dot
            each([&](float, float, int, int) { return rgb(.02f, .04f, .16f); });
            const double sec = std::fmod(x.now.second, 60.),
                         hand[3] = {x.now.second / 43200. * 6.2832, x.now.second / 3600. * 6.2832,
                             std::floor(sec) / 60. * 6.2832};
            const float cx = W * .5f, cy = H * .5f, R = 40;
            for (int a = 0; a < 12; ++a) {
                const float q = a * .5236f;
                for (float r = R - 5; r < R; r += .5f)
                    small[size_t(cy - std::cos(q) * r) * W + size_t(cx + std::sin(q) * r)] = rgb(.9f, .85f, .5f);
            }
            for (int h = 0; h < 3; ++h)
                for (float r = 0; r < R * (h == 0 ? .5f : .82f); r += .4f)
                    small[size_t(cy - std::cos(hand[h]) * r) * W + size_t(cx + std::sin(hand[h]) * r)] =
                        h == 2 ? rgb(1, .3f, .2f) : rgb(.95f, .95f, .95f);
            text("GOOD NIGHT", W / 2 - 30, H - 16, rgb(.9f, .85f, .5f));
        } else
            each([&](float, float, int i, int j) {
                const float d = std::hypot(float(i) - W * .5f, float(j) - H * .5f);
                const float v = m < 53 ? (std::max)(0.f, 1.f - d / 2.2f) : 0.f;
                return rgb(v, v, v);
            });
    } else if (s.channel == 1 || s.channel == 3) {               // a desk, a head without a face, a caption
        const float nod = .012f * float(std::sin(t * 2.3)) + .01f * float(std::sin(t * 5.1));
        const bool one = s.channel == 1;
        each([&](float u, float v, int, int) {
            float r = one ? .05f + .10f * v : .30f, g = one ? .10f + .12f * v : .10f, b = one ? .30f + .25f * v : .12f;
            if (std::fabs(std::sin(u * 14.f + float(t) * .15f)) < .12f) { r += .05f; g += .06f; b += .08f; }
            const float hx = (u - .5f) / .105f, hy = (v - .36f - nod) / .135f;
            if (v > .56f && std::fabs(u - .5f) < .10f + (v - .56f) * .75f && v < .80f) {
                r = one ? .10f : .45f;
                g = one ? .10f : .38f;
                b = one ? .14f : .30f;
                if (std::fabs(u - .5f) < .03f && v < .70f) {
                    r = .85f;
                    g = .85f;
                    b = .82f;
                }
                if (std::fabs(u - .5f) < .012f && v < .72f) {
                    r = .6f;
                    g = .1f;
                    b = .1f;
                }
            }
            if (hx * hx + hy * hy < 1) {
                r = .66f;
                g = .48f;
                b = .38f;
                if (hy < -.35f) {
                    r = .20f;
                    g = .13f;
                    b = .09f;
                }
            }
            if (v > .78f) { r = .28f; g = .17f; b = .09f; }
            if (v > .85f && v < .97f && u > .06f && u < .94f) {
                r = one ? .75f : .10f;
                g = one ? .08f : .35f;
                b = one ? .08f : .15f;
            }
            return rgb(r, g, b);
        });
        const std::string h = headline(x, int(t / 18.) % 4).title.substr(0, 17);
        text(h.c_str(), 10, int(H * .87f), 0xFFFFFFFFu);
    } else if (s.channel == 2) {                                 // a pitch from high up
        float px[22], py[22];
        const float bx = .5f + .36f * float(std::sin(t * .31)) * float(std::cos(t * .113)),
                    by = .52f + .30f * float(std::sin(t * .43 + 1.));
        for (int k = 0; k < 22; ++k) {
            const float hx = .12f + .76f * float(mix(unsigned(k) * 7u) & 255) / 255.f,
                        hy = .16f + .70f * float(mix(unsigned(k) * 13u) & 255) / 255.f, w = .35f + .25f * float(k % 3);
            px[k] = hx + (bx - hx) * w * .6f + .02f * float(std::sin(t * 1.7 + k));
            py[k] = hy + (by - hy) * w * .6f + .02f * float(std::cos(t * 1.3 + k * 2));
        }
        each([&](float u, float v, int, int) {
            float g = std::fmod(u * 9.f, 1.f) < .5f ? .36f : .30f, r = .08f, b = .07f;
            const bool line = std::fabs(u - .5f) < .005f ||
                              std::fabs(std::hypot((u - .5f) * 1.3f, v - .52f) - .14f) < .006f ||
                              std::fabs(v - .10f) < .006f || std::fabs(v - .94f) < .006f ||
                              std::fabs(u - .04f) < .005f || std::fabs(u - .96f) < .005f;
            if (line) { r = g = b = .75f; }
            for (int k = 0; k < 22; ++k)
                if (std::fabs(u - px[k]) < .011f && std::fabs(v - py[k]) < .017f) {
                    r = k < 11 ? .85f : .15f;
                    g = k < 11 ? .12f : .22f;
                    b = k < 11 ? .12f : .75f;
                }
            if (std::fabs(u - bx) < .006f && std::fabs(v - by) < .008f) r = g = b = 1;
            return rgb(r, g, b);
        });
        text("TOWN 0 GASWKS 0", 6, 2, 0xFFFFFFFFu);
    } else if (s.channel == 4) {                                 // the sea, live, from the pier
        const float day = x.now.hour() >= 7 && x.now.second / 60 < x.sunset() ? 1.f : .16f;
        each([&](float u, float v, int i, int j) {
            if (v < .42f) return rgb((.45f + .3f * v) * day, (.55f + .3f * v) * day, (.70f + .15f * v) * day);
            const float deep = (v - .42f) / .58f,
                        w = std::sin((u * 9.f / (deep + .12f)) + float(t) * .8f + std::sin(v * 40.f + float(t))) * .5f +
                            .5f;
            const float foam = std::fabs(std::sin(v * 26.f / (deep + .3f) - float(t) * .7f + u * 2.f)) < .10f * deep
                                   ? .35f
                                   : 0.f;
            const float n = float(mix(uint32_t(i * 13 + j * 977) + frame / 6) & 31) / 500.f;
            return rgb((.10f + .10f * w + foam + n) * day, (.24f + .14f * w + foam + n) * day,
                (.30f + .14f * w + foam + n) * day);
        });
    } else {                                                     // the fifth: everything at once
        const float q = float(std::sin(t * 3.1)) * .5f + .5f;
        each([&](float u, float v, int, int) {
            const float a = std::atan2(v - .5f, u - .5f),
                        ray = std::fmod(a * 2.2f + float(t) * .9f + 20.f, 1.f) < .5f ? 1.f : .55f;
            float r = .95f * ray, g = (.25f + .4f * q) * ray, b = (.65f - .4f * q) * ray;
            const float d = std::hypot((u - .5f) * 1.25f, v - .46f);
            if (d < .20f) {
                r = 1.f;
                g = .92f;
                b = .35f + .4f * q;
                if (d < .13f) {
                    r = .1f;
                    g = .1f;
                    b = .4f;
                }
            }
            return rgb(r, g, b);
        });
        text(int(t) % 2 ? "IS IT THE LAMP?" : "IT'S THE LAMP!!", W / 2 - 45, H - 22, 0xFFFFFFFFu);
    }
    // To full size, softened across, and with what a poor aerial adds.
    const float weak = float((std::max)(0., 1 - s.quality));
    for (int j = 0; j < kHigh; ++j) {
        const uint32_t* a = small.data() + size_t(j / 4) * W;
        for (int i = 0; i < kWide; ++i) {
            const int k = i / 4;
            const float w = float(i % 4) / 4.f;
            const uint32_t p = a[k], q = a[(std::min)(k + 1, W - 1)];
            uint32_t o = 0xFF000000u;
            for (int c = 0; c < 24; c += 8) {
                float v = float(p >> c & 255) * (1 - w) + float(q >> c & 255) * w;
                if (weak > .02f) v += (float(mix(uint32_t(i / 2 * 31 + j * 1009) ^ frame * 77u) & 255) - 128.f) * weak;
                o |= uint32_t((std::min)(255.f, (std::max)(0.f, v))) << c;
            }
            rgba[size_t(j) * kWide + i] = o;
        }
    }
}
}  }  // namespace trmod::teletext
