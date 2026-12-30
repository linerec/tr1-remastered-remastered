#include "sound_mix.h"
#include "vorbis.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <sstream>

namespace trmod { namespace sound {
// One clip's Ogg decoder; a clip has one voice at most. After decode_ogg() only the audio thread touches it. buf holds frames
// [start, start + count), and the decoder delivers frame start + count next.
struct Stream {
    static constexpr size_t kChunk = 4096;
    stb_vorbis* dec = nullptr;
    size_t start = 0, count = 0;
    bool failed = false;
    int16_t buf[kChunk * 2];
    ~Stream() { if (dec) stb_vorbis_close(dec); }
    float at(const Clip& c, size_t f, int ch);
};

float Stream::at(const Clip& c, size_t f, int ch) {
    if (failed || !dec) return 0;
    const size_t k = static_cast<size_t>(c.channels);
    if (f - start < count) return buf[(f - start) * k + ch];
    // Behind the buffer (a loop or a restart) or far ahead: seek. Just ahead: decode on and drop the frames between.
    if (f < start || f > start + count + 8 * kChunk) {
        if (!stb_vorbis_seek(dec, static_cast<unsigned>(f))) { failed = true; return 0; }
        start = f; count = 0;
    }
    while (f - start >= count) {
        if (count) {   // keep the newest frame: interpolation reads the frame before f too
            memmove(buf, buf + (count - 1) * k, k * sizeof(int16_t));
            start += count - 1; count = 1;
        }
        const int got = stb_vorbis_get_samples_short_interleaved(dec, c.channels, buf + count * k, static_cast<int>((kChunk - count) * k));
        if (got <= 0) return 0;   // the data ends before its stated length: silence here, and the loop seeks back
        count += static_cast<size_t>(got);
    }
    return buf[(f - start) * k + ch];
}

namespace {
template<class T> T clamp(T v, T lo, T hi) { return (std::min)(hi, (std::max)(lo, v)); }
std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
template<class T> bool numbers(const std::string& s, std::vector<T>& values) {
    std::istringstream in(s); T v;
    while (in >> v) { if (!std::isfinite(static_cast<double>(v))) return false; values.push_back(v); }
    return in.eof() && !values.empty();
}
std::vector<std::string> words(const std::string& s) {
    std::istringstream in(s); std::vector<std::string> out; std::string w;
    while (in >> w) out.push_back(w);
    return out;
}
bool safe_file(const std::string& s) {
    return !s.empty() && s.find_first_of("/\\:") == std::string::npos && s != "." && s != "..";
}
uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t u32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
// Loud things on top of each other bend towards the top; they do not hit it.
float round_top(float v) {
    constexpr float knee = 25000, over = 7500;
    const float a = std::fabs(v);
    return a <= knee ? v : std::copysign(knee + over * std::tanh((a - knee) / over), v);
}
float approach(float v, float target, float step) { return v + clamp(target - v, -step, step); }
float sample(const Clip& c, double pos, int channel) {
    const size_t frames = c.pcm.size() / c.channels;
    const size_t i = (std::min)(static_cast<size_t>(pos), frames - 1);
    const size_t j = (std::min)(i + 1, frames - 1);
    const int ch = c.channels == 1 ? 0 : channel;
    const float a = static_cast<float>(c.pcm[i * c.channels + ch]);
    return a + (static_cast<float>(c.pcm[j * c.channels + ch]) - a) * static_cast<float>(pos - i);
}
// A clip's sample at a fractional frame: whole WAVs from memory, Ogg clips from their head or the voice's decoder.
float voice_sample(const Clip& c, double pos, int channel) {
    if (c.ogg.empty()) return sample(c, pos, channel);
    const size_t n = c.frames, head = c.pcm.size() / c.channels;
    const size_t i = (std::min)(static_cast<size_t>(pos), n - 1), j = (std::min)(i + 1, n - 1);
    const int ch = c.channels == 1 ? 0 : channel;
    auto at = [&](size_t f) -> float {
        if (f < head) return static_cast<float>(c.pcm[f * c.channels + ch]);
        return c.stream ? c.stream->at(c, f, ch) : 0.0f;
    };
    const float a = at(i);
    return a + (at(j) - a) * static_cast<float>(pos - i);
}
bool digits(const std::string& s) {
    return !s.empty() && s.size() <= 4 && std::all_of(s.begin(), s.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
}
// "98 99 119-172": numbers and inclusive ranges of room numbers 0..4095.
bool room_list(const std::string& s, std::vector<int>& rooms) {
    for (const std::string& w : words(s)) {
        const size_t dash = w.find('-');
        const std::string a = w.substr(0, dash), b = dash == std::string::npos ? a : w.substr(dash + 1);
        if (!digits(a) || !digits(b)) return false;
        const int lo = std::stoi(a), hi = std::stoi(b);
        if (lo > hi || hi >= 4096 || rooms.size() + (hi - lo + 1) > 4096) return false;
        for (int r = lo; r <= hi; ++r) rooms.push_back(r);
    }
    return !rooms.empty();
}
}

bool track_file(const std::string& value, std::string& path) {
    // Only the names actually shipped in the game. Scripts cannot supply paths.
    if (value == "1:SNOW" || value == "1:SNOW:JA") {
        path = value == "1:SNOW" ? "..\\TRACKS\\SNOW.OGG" : "..\\TRACKS\\JA\\SNOW.OGG";
        return true;
    }
    for (const char* lang : {"EN", "DE", "FR", "JA", "RU"}) {
        if (value == std::string("1:CAFE:") + lang) {
            path = std::string("..\\TRACKS\\") + lang + "\\CAFE.OGG";
            return true;
        }
    }
    const size_t colon = value.find(':');
    if (colon == std::string::npos) return false;
    const std::string game = value.substr(0, colon), number = value.substr(colon + 1);
    if (game.size() != 1 || game[0] < '1' || game[0] > '3' || !digits(number) || number.size() > 3) return false;
    path = "..\\..\\" + game + "\\TRACKS\\" + std::to_string(std::stoi(number)) + ".OGG";
    return true;
}

void parse(const std::string& text, const std::string& file, Bank& bank) {
    int level = 0, line = 0, start = 0;
    std::string kind; Space space; Entry entry; bool bad = false, placed = false;
    auto problem = [&](const char* message) {
        bank.problems.push_back(file + ":" + std::to_string(line) + ": " + message); bad = true;
    };
    auto flush = [&]() {
        if (kind == "space" && !bad) {
            if (space.rooms.empty() && !space.area && !space.outside) problem("space needs rooms, area or where = outdoors");
            for (const Space& s : bank.spaces) if (s.level == level && s.id == space.id) problem("duplicate space id");
            if (!bad) bank.spaces.push_back(space);
        }
        if ((kind == "bed" || kind == "sound") && !bad) {
            if (entry.files.empty()) problem("sound needs a file");
            if (entry.cue != score::Quiet) {
                entry.where.clear();
                if (level != 0 || placed || entry.positioned) problem("score needs an unpositioned Home bed");
                entry.music = true;
                for (const Entry& e : bank.entries) if (e.cue == entry.cue) problem("duplicate score cue");
            }
            if (!entry.follow.empty() && (entry.files.size() != 1 || entry.follow == entry.id))
                problem("follow needs one file and a different sound id");
            for (const Entry& e : bank.entries) if (e.level == level && e.id == entry.id) problem("duplicate sound id");
            if (bank.entries.size() >= kMaxSounds) problem(("sound entries " + std::to_string(bank.entries.size()+1) + ", limit " + std::to_string(kMaxSounds)).c_str()); // JOY net
            if (!bad) bank.entries.push_back(entry);
        }
    };
    std::istringstream input(text); std::string s;
    while (std::getline(input, s)) {
        ++line;
        if (line == 1 && s.compare(0, 3, "\xEF\xBB\xBF") == 0) s.erase(0, 3);
        s = trim(s.substr(0, s.find_first_of(";#")));
        if (s.empty()) continue;
        if (s[0] == '[') {
            const int next = line; line = start; flush(); line = next; start = line;
            kind.clear(); bad = false; placed = false;
            if (s.back() != ']') { problem("unfinished section"); continue; }
            auto w = words(s.substr(1, s.size() - 2));
            if (w.empty()) { problem("empty section"); continue; }
            kind = w[0];
            if (kind == "level" && w.size() == 1) continue;
            if ((kind != "space" && kind != "bed" && kind != "sound") || w.size() != 2) {
                problem("expected [level], [space id], [bed id] or [sound id]"); continue;
            }
            space = Space(); space.id = w[1]; space.level = level;
            entry = Entry(); entry.id = w[1]; entry.level = level; entry.bed = kind == "bed";
            entry.source = file; entry.line = line; entry.where = {"everywhere"};
            continue;
        }
        const size_t eq = s.find('=');
        if (eq == std::string::npos) { problem("expected key = value"); continue; }
        const std::string key = trim(s.substr(0, eq)), value = trim(s.substr(eq + 1));
        std::vector<float> f; const bool numeric = numbers(value, f);
        auto count = [&](size_t n) { return numeric && f.size() == n; };
        if (kind == "level") {
            std::vector<int> n;
            if (key != "level" || !numbers(value, n) || n.size() != 1 || n[0] < 0 || n[0] > 255)
                problem("invalid level");
            else level = n[0];
        } else if (kind == "space") {
            if (key == "rooms") {
                std::vector<int> n;
                if (!room_list(value, n)) problem("invalid rooms");
                else space.rooms = n;
            } else if (key == "area" && count(4) && f[0] <= f[2] && f[1] <= f[3]) {
                space.area = true; space.x0 = f[0]; space.z0 = f[1]; space.x1 = f[2]; space.z1 = f[3];
            } else if (key == "height" && count(2) && f[0] <= f[1]) {
                space.height = true; space.y0 = f[0]; space.y1 = f[1];
            } else if (key == "where" && value == "outdoors") space.outside = true;
            else if (key == "reverb") {
                const auto w = words(value); const char* types[] = {"off", "room", "small", "studio", "large", "hall", "echo"};
                int t = -1; for (int i = 0; i < 7; ++i) if (!w.empty() && w[0] == types[i]) t = i;
                std::vector<int> n;
                if (t == 0 && w.size() == 1) { space.type = 0; space.amount = 0; }
                else if (t >= 0 && w.size() == 2 && numbers(w[1], n) && n.size() == 1 && n[0] >= 0 && n[0] <= 4) {
                    space.type = t; space.amount = t ? n[0] : 0;
                } else problem("invalid reverb type or amount (0..4)");
            } else problem("unknown or invalid space property");
        } else if (kind == "bed" || kind == "sound") {
            std::string track;
            if (key == "file" && safe_file(value)) { entry.files.push_back(value); entry.file_lines.push_back(line); }
            else if (key == "track" && track_file(value, track)) { entry.files.push_back(track); entry.file_lines.push_back(line); }
            else if (key == "follow" && !entry.bed && entry.follow.empty() && words(value).size() == 1)
                entry.follow = value;
            else if (key == "volume" && count(1) && f[0] >= 0 && f[0] <= 100) entry.volume = f[0] / 100;
            else if (key == "fade" && entry.bed && count(1) && f[0] >= 0 && f[0] <= 60000) entry.fade = f[0];
            else if (key == "range" && count(2) && f[0] >= 0 && f[1] > f[0]) { entry.inner = f[0]; entry.outer = f[1]; }
            else if (key == "bus" && (value == "sfx" || value == "music")) entry.music = value == "music";
            else if (key == "start" && entry.bed && (value == "resume" || value == "begin")) entry.begin = value == "begin";
            else if (key == "score" && entry.bed && entry.cue == score::Quiet) {
                entry.cue = score::parse(value.c_str());
                if (entry.cue == score::Quiet) problem("invalid score cue");
            }
            else if (key == "stand_in" && entry.bed && (value == "yes" || value == "no")) entry.stand_in = value == "yes";
            else if (key == "where" && entry.bed && !value.empty()) { entry.where = words(value); placed = true; }
            else if (key == "near" && entry.bed && count(2)) { entry.positioned = true; entry.at.x = f[0]; entry.at.z = f[1]; }
            else if (key == "at" && !entry.bed && count(3)) {
                entry.positioned = true; entry.at.x = f[0]; entry.at.z = f[1]; entry.at.y = f[2] / 1024;
            } else problem("unknown or invalid sound property");
        } else problem("property outside a valid section");
    }
    line = start; flush();
}

std::vector<uint8_t> classify(const std::vector<Room>& rooms) {
    std::vector<uint8_t> in(rooms.size());
    for (size_t i = 0; i < rooms.size(); ++i) in[i] = !(rooms[i].flags & 0x100);
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < rooms.size(); ++i) {
            if (!in[i]) continue;
            int cells = 0, open = 0;
            for (const Sector& s : rooms[i].sectors) {
                if (s.floor == -127) continue;
                ++cells;
                open += s.above != 255 && s.above >= 0 && static_cast<size_t>(s.above) < rooms.size() && !in[s.above];
            }
            if (open && open * 5 >= cells) { in[i] = 0; again = true; }
        }
    }
    return in;
}
int choose_space(const Bank& bank, int level, int room, Point p, bool outside) {
    int fallback = -1;
    for (size_t i = 0; i < bank.spaces.size(); ++i) {
        const Space& s = bank.spaces[i];
        if (s.level != level) continue;
        const bool room_match = std::find(s.rooms.begin(), s.rooms.end(), room) != s.rooms.end();
        const bool area_match = s.area && p.x >= s.x0 && p.x <= s.x1 && p.z >= s.z0 && p.z <= s.z1;
        const bool height_match = !s.height || (p.y * 1024 >= s.y0 && p.y * 1024 <= s.y1);
        if ((room_match || area_match) && height_match) return static_cast<int>(i);
        if (s.outside && outside && fallback < 0 && height_match) fallback = static_cast<int>(i);
    }
    return fallback;
}
int fallback_space(const Bank& bank, int level) {
    for (size_t i = 0; i < bank.spaces.size(); ++i)
        if (bank.spaces[i].level == level && bank.spaces[i].outside) return static_cast<int>(i);
    return -1;
}
int Hold::update(int next, uint64_t now) {
    if (value == -999) value = candidate = next;
    if (candidate != next) { candidate = next; since = now; }
    if (now - since >= 300) value = candidate;
    return value;
}
float distance_gain(float d, float inner, float outer) {
    const float t = clamp((d - inner) / (outer - inner), 0.0f, 1.0f);
    return 1 - t * t * (3 - 2 * t);
}
float pan(Point l, Point s, float fx, float fz) {
    const float dx = s.x - l.x, dz = s.z - l.z;
    const float len = std::sqrt((dx * dx + dz * dz) * (fx * fx + fz * fz));
    return len > 0.0001f ? clamp((dx * fz - dz * fx) / len, -1.0f, 1.0f) : 0;
}

bool decode_wav(const std::vector<uint8_t>& b, Clip& clip, std::string& error) {
    clip = Clip();
    auto fail = [&](const char* why) { error = why; clip.pcm.clear(); return false; };
    if (b.size() < 12 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) return fail("not a RIFF WAVE file");
    const uint64_t end64 = uint64_t(u32(b.data() + 4)) + 8;
    if (end64 > b.size() || end64 < 12) return fail("truncated RIFF");
    const size_t end = static_cast<size_t>(end64);
    const uint8_t *fmt = nullptr, *data = nullptr; size_t fn = 0, dn = 0; uint32_t fact = 0;
    for (size_t p = 12; p < end;) {
        if (end - p < 8) return fail("truncated chunk header");
        const size_t n = u32(b.data() + p + 4);
        if (n > end - p - 8) return fail("truncated chunk");
        if (!memcmp(b.data() + p, "fmt ", 4)) { fmt = b.data() + p + 8; fn = n; }
        if (!memcmp(b.data() + p, "data", 4)) { data = b.data() + p + 8; dn = n; }
        if (!memcmp(b.data() + p, "fact", 4) && n >= 4) fact = u32(b.data() + p + 8);
        p += 8 + n + (n & 1);
        if (p > end) return fail("missing chunk padding");
    }
    if (!fmt || fn < 16 || !data || !dn) return fail("missing fmt or data");
    const int format = u16(fmt), ch = u16(fmt + 2), align = u16(fmt + 12), bits = u16(fmt + 14);
    const uint32_t rate = u32(fmt + 4);
    if ((ch != 1 && ch != 2) || (rate != 22050 && rate != 44100)) return fail("expected mono/stereo at 22050 or 44100 Hz");
    clip.channels = ch; clip.rate = static_cast<int>(rate);
    constexpr size_t limit = 32 * 1024 * 1024; // int16 samples: 64 MiB per decoded file
    if (format == 1) {
        if (bits != 16 || align != ch * 2 || dn % align || dn / 2 > limit) return fail("invalid or oversized PCM16 data");
        clip.pcm.resize(dn / 2);
        for (size_t i = 0; i < dn / 2; ++i) clip.pcm[i] = static_cast<int16_t>(u16(data + i * 2));
    } else if (format == 0x11) {
        if (bits != 4 || fn < 20 || u16(fmt + 16) < 2 || align < 4 * ch || dn % align || (align - 4 * ch) % (4 * ch))
            return fail("invalid IMA block layout");
        const int samples = 1 + (align - 4 * ch) * 2 / ch;
        if (u16(fmt + 18) != samples || dn / align > limit / (static_cast<size_t>(samples) * ch)) return fail("invalid or oversized IMA samples per block");
        static const int steps[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
        static const int adjust[8] = {-1,-1,-1,-1,2,4,6,8};
        clip.pcm.reserve(dn / align * samples * ch);
        for (size_t p = 0; p < dn; p += align) {
            int pred[2] = {}, index[2] = {};
            const size_t base = clip.pcm.size(); clip.pcm.resize(base + samples * ch);
            for (int c = 0; c < ch; ++c) {
                pred[c] = static_cast<int16_t>(u16(data + p + c * 4)); index[c] = data[p + c * 4 + 2];
                if (index[c] > 88 || data[p + c * 4 + 3]) return fail("invalid IMA predictor header");
                clip.pcm[base + c] = static_cast<int16_t>(pred[c]);
            }
            int frame = 1;
            for (int offset = 4 * ch; offset < align; offset += 4 * ch, frame += 8) {
                for (int c = 0; c < ch; ++c) for (int k = 0; k < 8; ++k) {
                    const int nibble = (data[p + offset + c * 4 + k / 2] >> (4 * (k & 1))) & 15;
                    const int step = steps[index[c]];
                    const int diff = (step >> 3) + ((nibble & 1) ? step >> 2 : 0) + ((nibble & 2) ? step >> 1 : 0) + ((nibble & 4) ? step : 0);
                    pred[c] = clamp(pred[c] + ((nibble & 8) ? -diff : diff), -32768, 32767);
                    index[c] = clamp(index[c] + adjust[nibble & 7], 0, 88);
                    clip.pcm[base + (frame + k) * ch + c] = static_cast<int16_t>(pred[c]);
                }
            }
        }
        if (fact) {
            if (fact > clip.pcm.size() / ch) return fail("fact exceeds decoded sample count");
            clip.pcm.resize(static_cast<size_t>(fact) * ch);
        }
    } else return fail("expected PCM16 or IMA ADPCM (0x11)");
    error.clear(); return !clip.pcm.empty();
}

bool is_ogg(const std::vector<uint8_t>& b) { return b.size() >= 4 && !memcmp(b.data(), "OggS", 4); }

bool decode_ogg(std::vector<uint8_t> bytes, Clip& clip, std::string& error) {
    clip = Clip();
    if (!is_ogg(bytes) || bytes.size() > INT_MAX) { error = "not an Ogg file"; return false; }
    int code = 0;
    stb_vorbis* v = stb_vorbis_open_memory(bytes.data(), static_cast<int>(bytes.size()), &code, nullptr);
    if (!v) { error = "not a readable Ogg Vorbis stream (mono or stereo)"; return false; }
    const stb_vorbis_info info = stb_vorbis_get_info(v);
    const unsigned frames = stb_vorbis_stream_length_in_samples(v);
    const char* why = nullptr;
    if (info.channels < 1 || info.channels > 2 || info.sample_rate < 8000 || info.sample_rate > 96000 ||
        frames == 0 || frames == UINT_MAX || frames > 3600u * info.sample_rate)
        why = "expected mono or stereo Vorbis at 8000..96000 Hz, at most an hour long";
    else {
        // The first frames stay decoded: a loop's seam and a restart read them while the stream catches up.
        const size_t ch = static_cast<size_t>(info.channels), head = (std::min)(static_cast<size_t>(frames), kHead);
        clip.pcm.resize(head * ch);
        size_t got = 0;
        while (got < head) {
            const int n = stb_vorbis_get_samples_short_interleaved(v, info.channels, clip.pcm.data() + got * ch, static_cast<int>((head - got) * ch));
            if (n <= 0) break;
            got += static_cast<size_t>(n);
        }
        if (got < head) why = "Ogg Vorbis data ends early";
    }
    stb_vorbis_close(v);
    if (why) { clip = Clip(); error = why; return false; }
    clip.rate = static_cast<int>(info.sample_rate); clip.channels = info.channels; clip.frames = frames;
    clip.ogg = std::move(bytes);
    clip.stream = std::make_shared<Stream>();
    clip.stream->dec = stb_vorbis_open_memory(clip.ogg.data(), static_cast<int>(clip.ogg.size()), &code, nullptr);
    if (!clip.stream->dec) { clip = Clip(); error = "no decoder for this Ogg file"; return false; }
    error.clear(); return true;
}

int Mixer::cursor(size_t index, uint32_t serial) const {
    if (index >= clocks_.size() || !serial) return -1;
    const uint64_t clock = clocks_[index].load(std::memory_order_relaxed);
    if (uint32_t(clock >> 32) != serial) return 0;
    const uint32_t ms = uint32_t(clock);
    return ms == UINT32_MAX ? -1 : int(ms);
}

float Mixer::RainChannel::sample(unsigned bits, float cutoff) {
    // Soft background wash with sparse, short transients on hard surfaces.
    const float n=float(bits >> 8)*(2.f/16777216.f)-1.f;
    distant+=.024f*(n-distant);
    nearBed+=.41f*(n-nearBed);
    const float hit=(bits & 1023u)<3 ? n : 0.f;
    drip=.957f*drip+hit-last;
    last=hit;
    const float value=1970.f*distant+415.f*nearBed+1560.f*drip;
    low+=cutoff*(value-low);
    return low;
}

void Mixer::render(int16_t* stereo, size_t frames, const State& state, uint64_t now) {
    const bool changing = bank_ != state.bank;
    if (changing && master_ == 0) silence(state.bank);
    const bool running = state.active && state.tick && now >= state.tick && now - state.tick <= 250;
    const bool audible = running && bank_ == state.bank;
    // The state of the old bank is not interpreted with new indices while it fades out.
    const size_t count = bank_ ? (std::min)(bank_->entries.size(), kMaxSounds) : 0;
    std::array<float, kMaxSounds> gains{}, filters{}, left{}, right{}, targets{};
    for (size_t i = 0; i < count; ++i) {
        const Entry& e = bank_->entries[i]; Voice& v = voices_[i];
        if (e.clips.empty()) continue;
        const Control& control = state.controls[i];
        bool wanted = e.level == state.level;
        float muffled = 1;
        bool fresh = false;   // a one-shot starting from silence: its place is right from the first sample
        if (e.bed) {
            bool match = e.cue != score::Quiet && e.cue == state.cue, outdoor_bed = false;
            if (match && audible && !state.carRadio && v.envelope == 0 && state.music > 0)
                music_starts_.fetch_or(1u << e.cue, std::memory_order_relaxed);
            const bool region = state.region >= 0 && static_cast<size_t>(state.region) < bank_->spaces.size();
            for (const std::string& w : e.where) {
                // Indoors, the beds of outdoors and of the outdoor place the camera came in from stay, muffled.
                outdoor_bed = outdoor_bed || w == "outdoors" || (region && w == bank_->spaces[state.region].id);
                match = match || w == "everywhere" || (w == "outdoors" && state.outside) || (w == "indoors" && !state.outside);
                if (state.space >= 0 && static_cast<size_t>(state.space) < bank_->spaces.size()) match = match || w == bank_->spaces[state.space].id;
            }
            if (!match && outdoor_bed && !state.outside) { match = true; muffled = 0.18f; }
            wanted = wanted && match && !(e.stand_in && state.own);
            if (v.variant < 0) { v.variant = 0; v.playing = true; }
        } else {
            if (bank_ == state.bank && v.serial != control.serial && v.envelope == 0) {
                v.serial = control.serial; v.variant = control.variant; v.pos = 0;
                v.playing = control.playing; v.low[0] = v.low[1] = 0;
                fresh = true;
            }
            wanted = wanted && v.playing && control.playing && v.serial == control.serial;
            // Exclude only the original musical stems when their replacement is present.
            // Dialogue, foley and the stems' subtitle clocks continue to run.
            if (score::story(state.cue) && e.music && e.id.compare(0,4,"reel")==0)
                muffled = 0.f;
            // Positioned one-shots are treated as exterior sources when the listener is inside.
            if (e.positioned && !state.outside) muffled = 0.35f;
        }
        float dist = 1, far = 0, p = 0;
        if (e.positioned) {
            const float dx = e.at.x - state.eye.x, dz = e.at.z - state.eye.z;
            const float dy = e.bed ? 0 : e.at.y - state.eye.y;
            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            dist = distance_gain(d, e.inner, e.outer); far = clamp(d / e.outer, 0.0f, 1.0f);
            if (!e.bed) p = pan(state.eye, e.at, state.forward_x, state.forward_z);
        }
        targets[i] = wanted ? 1.0f : 0.0f;
        // JOY sound. A captioned line can start outside a dialogue. Include music followers.
        const float spoken = 1 - .55f * clamp(state.speech, 0.f, 1.f);
        const float bedGain = e.cue != score::Quiet ? (std::min)(spoken, state.dialogue ? .52f : 1.f) :
                              e.bed ? state.beds * spoken : e.music ? spoken : 1.f;
        gains[i] = e.volume * (e.music ? state.music : state.sfx) * bedGain * dist * muffled * (state.water ? 0.45f : 1) * (e.bed ? 1.f : control.gain);
        filters[i] = state.water ? 0.045f : muffled < 1 ? 0.08f : 1 - far * 0.88f;
        left[i] = e.positioned && !e.bed ? std::sqrt((1 - p) * 0.5f) : 1;
        right[i] = e.positioned && !e.bed ? std::sqrt((1 + p) * 0.5f) : 1;
        if (fresh) { v.gain = gains[i]; v.left = left[i]; v.right = right[i]; v.filter = filters[i]; }
    }
    // The motorbike's engine: where the listener hears it, then in pieces into the mix below.
    EngineSound engine = state.engine;
    const float ex = state.engine_at.x - state.eye.x, ey = state.engine_at.y - state.eye.y, ez = state.engine_at.z - state.eye.z;
    // Motors made by code came out 3.8 dB above the same ones with recorded layers (tools/citywalk.cpp, 25 to 90 km/h): one loudness for both.
    const float made = bank_ && bank_->drive.ready() ? 1.f : .65f;
    const float aside = 1 - .62f * clamp(state.speech, 0.f, 1.f);              // under a voice the engine is 8 dB further away
    engine.gain *= aside * state.sfx * distance_gain(std::sqrt(ex * ex + ey * ey + ez * ez), 4, 60) * (state.water ? 0.45f : 1);
    engine.pan = pan(state.eye, state.engine_at, state.forward_x, state.forward_z) * 0.6f;
    engine.on = engine.on && running;
    // CAB2-only traffic also passes through sound::engine. Render the car
    // separately so nearby alarms keep their own gain and position.
    if (engine.car_model == 182 && (!bank_ || !bank_->drive.ready())) engine.car_model = 0;
    if (engine.car_model || street_tail_) {
        veh::AudioParams car{};
        car.on = engine.on && engine.car_model != 0;
        if (engine.car_model) {
            engine.on = false;
            car.model = veh::drive_model(engine.car_model);
            car.gear = engine.gear;
            car.open_air = engine.car_model == 182;
            car.timbre = car.open_air ? veh::Timbre::TwinBike :
                         engine.car_model == 138 ? veh::Timbre::BusDiesel :
                         engine.car_model == 140 ? veh::Timbre::Diesel4x4 :
                         engine.car_model == 119 ? veh::Timbre::Turbo6 : veh::Timbre::Inline4;
            car.gain = engine.gain * made;
            car.pan = engine.pan;
            car.rpm = engine.rpm;
            car.redline = engine.redline;
            car.load = engine.load;
            car.speed = car.on ? engine.speed : 0.f;
            car.top_speed = engine.top_speed;
            car.skid_slip = car.on ? engine.slip : 0.f;
            car.wet = state.rain;
            car.shift_dip = engine.shifting;
        }
        street_audio_.set(car);
        if (car.on) street_tail_ = 44100;
    }

    // Unified multi-timbre vehicle audio bridge (src/vehicle_sound_bridge.h, leaves src/sound.h untouched).
    veh_audio::Snapshot vsnap{};
    veh_audio::CueEvent vcues[veh_audio::kCueQueueCap]{};
    const int n_vcues = veh_audio::drain(vsnap, vcues, veh_audio::kCueQueueCap);
    if (vsnap.reset_pending) {
        veh_audio_.reset();
        veh_tail_ = 0;
    }
    for (int i = 0; i < n_vcues; ++i) {
        float cgain = vcues[i].trig.intensity * state.sfx * aside;
        float cpan  = vcues[i].trig.pan;
        if (vcues[i].positioned) {
            const Point cp{vcues[i].pos[0], vcues[i].pos[1], vcues[i].pos[2]};
            const float cx = cp.x - state.eye.x, cy = cp.y - state.eye.y, cz = cp.z - state.eye.z;
            const float cd = std::sqrt(cx * cx + cy * cy + cz * cz);
            cgain *= distance_gain(cd, 4.0f, 60.0f) * (state.water ? 0.45f : 1.0f);
            cpan = pan(state.eye, cp, state.forward_x, state.forward_z) * 0.6f;
        }
        if (cgain > 0.004f) {
            veh_audio_.trigger(vcues[i].trig.cue, cgain, cpan);
            veh_tail_ = 44100 * 2;
        }
    }
    veh::AudioParams vpar = vsnap.params;
    const Point vpos{vsnap.pos[0], vsnap.pos[1], vsnap.pos[2]};
    const float vx = vpos.x - state.eye.x, vy = vpos.y - state.eye.y, vz = vpos.z - state.eye.z;
    const float vd = std::sqrt(vx * vx + vy * vy + vz * vz);
    vpar.gain *= made * aside * state.sfx * distance_gain(vd, 4.0f, 60.0f) * (state.water ? 0.45f : 1.0f);
    vpar.pan = pan(state.eye, vpos, state.forward_x, state.forward_z) * 0.6f;
    vpar.on = vpar.on && running;
    vpar.horn_on = vpar.horn_on && running;
    vpar.alarm_on = vpar.alarm_on && running;
    if (!running) vpar.fire_intensity = 0.0f;
    veh_audio_.set(vpar);
    const bool veh_mix_on = (vsnap.active && running) || veh_tail_ > 0;
    if (vsnap.active && running) veh_tail_ = (std::max)(veh_tail_, 44100);

    const bool roof=!state.outside || state.underCover;
    const float rainGain=state.level==0 && !state.water && running ?
        state.rain*state.sfx*state.beds*(roof?.27f:1.f) : 0.f;
    constexpr size_t kPiece = 256;
    float piece[2][kPiece];
    float vpiece[2][kPiece];
    for (size_t frame = 0; frame < frames; ++frame) {
        if (frame % kPiece == 0) {
            const size_t chunk = (std::min)(kPiece, frames - frame);
            memset(piece, 0, sizeof(piece));
            if (street_tail_ > 0) {
                street_audio_.render(piece[0], piece[1], static_cast<int>(chunk));
                for (size_t j = 0; j < chunk; ++j) {
                    piece[0][j] *= 14000.f;
                    piece[1][j] *= 14000.f;
                }
                street_tail_ = (std::max)(0, street_tail_ - static_cast<int>(chunk));
                if (!street_tail_) street_audio_.reset();
            }
            engine_.render(piece[0], piece[1], chunk, engine);
            memset(vpiece, 0, sizeof(vpiece));
            if (veh_mix_on) veh_audio_.render(vpiece[0], vpiece[1], static_cast<int>(chunk), 44100.0f);
        }
        // Leave the cue running under the car radio. Keep ambience on the music bus,
        // speech, the engine and local radios audible. Fade out in 120 ms, in over 450 ms.
        scoreGain_ = approach(scoreGain_, state.carRadio ? 0.f : 1.f, 1.f / (state.carRadio ? 5292 : 19845));
        master_ = approach(master_, audible ? 1.0f : 0.0f, 1.0f / 4410);
        float sum[2] = {};
        if (rainGain>0 || waterGain_>0) {
            waterGain_=approach(waterGain_,rainGain,1.f/13230);
            waterCut_=approach(waterCut_,roof?.064f:.88f,1.f/8820);
            for(int ch=0;ch<2;++ch) {
                noise_^=noise_<<13;
                noise_^=noise_>>17;
                noise_^=noise_<<5;
                if(state.level==0)
                    sum[ch]=showers_[ch].sample(noise_,waterCut_)*master_*waterGain_;
            }
        }
        for (size_t i = 0; i < count; ++i) {
            const Entry& e = bank_->entries[i]; Voice& v = voices_[i];
            if (v.variant < 0 || static_cast<size_t>(v.variant) >= e.clips.size()) continue;
            const Clip& c = e.clips[v.variant]; const size_t n = length(c);
            if (!n) continue;
            const float ms = e.bed ? (std::max)(10.0f, e.fade) : targets[i] ? 10.0f : 100.0f;
            v.envelope = approach(v.envelope, targets[i], 1000.0f / (44100 * ms));
            if (e.cue != score::Quiet) {
                const float speed = v.gain > gains[i] ? .00048f : .00012f;
                v.gain += (gains[i]-v.gain) * speed;
                if (std::fabs(gains[i]-v.gain)<.0001f) v.gain = gains[i];
            } else v.gain = approach(v.gain, gains[i], 1.0f / 2205);
            v.left = approach(v.left, left[i], 1.0f / 2205); v.right = approach(v.right, right[i], 1.0f / 2205);
            v.filter = approach(v.filter, filters[i], 1.0f / 2205);
            if (v.envelope == 0) { if (e.bed && e.begin) v.pos = 0; continue; }
            if (!v.playing || v.pos >= n) continue;
            // Equal-power place fade. Smooth 10 ms overlap joins even a badly cut ambience file.
            const double seam = (std::min)(c.rate * 0.01, static_cast<double>(n) / 4);
            float gain = std::sin(v.envelope * 1.57079632679f) * v.gain * master_;
            if (e.cue != score::Quiet) gain *= scoreGain_;
            if (!e.bed) gain *= static_cast<float>((std::min)(1.0, (n - v.pos) / (c.rate * 0.01)));
            for (int ch = 0; ch < 2; ++ch) {
                float s = voice_sample(c, v.pos, ch);
                if (e.bed && seam >= 1 && v.pos >= n - seam) {
                    const double t = v.pos - (n - seam);
                    const float mix = static_cast<float>(t / seam);
                    s = s * (1 - mix) + voice_sample(c, t, ch) * mix;
                }
                v.low[ch] += v.filter * (s - v.low[ch]);
                sum[ch] += v.low[ch] * gain * (ch ? v.right : v.left);
            }
            // It runs on while the mix fades out (a held sample would thump) and stands still once silent.
            if (master_ > 0) v.pos += static_cast<double>(c.rate) / 44100;
            if (v.pos >= n) {
                if (e.bed) v.pos = (seam >= 1 ? seam : 0) + (v.pos - n);
                else { v.playing = false; v.envelope = 0; }
            }
        }
        engine_cut_ = approach(engine_cut_, state.water ? 0.045f : 1.0f, 1.0f / 2205);
        for (int ch = 0; ch < 2; ++ch) {
            engine_low_[ch] += engine_cut_ * (piece[ch][frame % kPiece] - engine_low_[ch]);
            sum[ch] += engine_low_[ch] * master_;
        }
        if (veh_mix_on) {
            veh_cut_ = approach(veh_cut_, state.water ? 0.045f : 1.0f, 1.0f / 2205);
            for (int ch = 0; ch < 2; ++ch) {
                veh_low_[ch] += veh_cut_ * (vpiece[ch][frame % kPiece] * 14000.0f - veh_low_[ch]);
                sum[ch] += veh_low_[ch] * master_;
            }
            if (veh_tail_ > 0) --veh_tail_;
        }
        for (int ch = 0; ch < 2; ++ch) if (sum[ch] != 0 && std::isfinite(sum[ch]))
            stereo[frame * 2 + ch] = static_cast<int16_t>(clamp(round_top(static_cast<float>(stereo[frame * 2 + ch]) + sum[ch]), -32768.0f, 32767.0f));
    }
    const uint64_t starts = street_audio_.take_starts() | veh_audio_.take_starts();
    if (starts) drive_starts_.fetch_or(starts, std::memory_order_relaxed);
    // Publish progress once per output buffer. No pointers cross back to the game.
    for (size_t i = 0; i < count; ++i) {
        const auto& v = voices_[i];
        if (!v.serial || v.variant < 0 || bank_->entries[i].bed ||
            size_t(v.variant) >= bank_->entries[i].clips.size()) continue;
        const auto& clip = bank_->entries[i].clips[v.variant];
        uint32_t ms = v.playing ? uint32_t(v.pos * 1000.0 / clip.rate) : UINT32_MAX;
        clocks_[i].store((uint64_t(v.serial) << 32) | ms, std::memory_order_relaxed);
    }
}
} }
