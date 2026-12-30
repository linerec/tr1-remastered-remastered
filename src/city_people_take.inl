// Called only for broad-phase candidates and people with an individual pose.
bool sample(const Person& p, double seconds, const char* clip, float time, Take& out, float& length) {
    if (!st.ok || p.look >= st.looks_n || st.brief[p.look].child) return false;
    const auto& b = st.brief[p.look];
    const auto& l = st.looks[p.look];
    const unsigned figure = l.kind & 255;
    if (figure >= 4) return false;
    const auto& s = p.now;
    Played a = {};
    length = 0;
    out.ahead = out.right = out.pace = 0;
    if (clip) for (size_t i = 0; i < st.names_n; ++i) {
        if (strncmp(clip, st.names[i].s, 32)) continue;
        const Set& set = st.fight[2*i + b.sex];
        if (!set.n || set.n > 6) break;
        const auto blow=fight::swing_of(clip); // BRAWL
        const unsigned index=set.clip[blow==fight::Other ? stir(p.look*131u)%set.n : unsigned(blow==fight::Stick && set.n>1)];
        if (index >= st.clips_n) break;
        const Clip& c = st.clips[index];
        if (!(c.fps > 0)) break;
        length = lasts(c)-(set.how==1 ? kFade : 0);
        a.row = between_rows(c, (std::min)(time*c.fps, float(c.rows-1)), false, a.part);
        const unsigned row = a.row&0x1ffffu;
        const auto* r = st.rows+row*128+124;
        const auto* next = st.rows+(row+1-(a.row>>17))*128+124;
        const float scale = 4*434*l.tall/32767;
        if (set.how==1) {
            out.pace = st.rows[(c.row+c.rows-1)*128+124]*scale/lasts(c);
        } else {
            out.ahead = (r[0]+(next[0]-r[0])*a.part)*scale;
            out.right = (r[1]+(next[1]-r[1])*a.part)*scale;
        }
        break;
    }
    if (!length) {
        const int act = s.beach && s.beach <= st.sea_n ? kSea+s.beach-1 : s.act < kActs ? int(s.act) : 0;
        a = play(b,p.look,act,s.manner < kManners ? s.manner : 0,s.bears ? s.bears : 255,s.walked,seconds,s.since);
    }
    const auto lerp = [](Four x, Four y, float t, bool rotation) {
        const float f = rotation && x.x*y.x+x.y*y.y+x.z*y.z+x.w*y.w < 0 ? -t : t;
        Four r = {x.x*(1-t)+y.x*f,x.y*(1-t)+y.y*f,x.z*(1-t)+y.z*f,x.w*(1-t)+y.w*f};
        if (!rotation) return r;
        float k = 1/std::sqrt((std::max)(1e-10f,r.x*r.x+r.y*r.y+r.z*r.z+r.w*r.w));
        return Four{r.x*k,r.y*k,r.z*k,r.w*k};
    };
    const float* base = st.joints + figure*kSlots*16;
    const float* fat = st.joints + st.figures*kSlots*16;
    constexpr int parent[] = {0,0,1,2,3,4,3,6,7,8,9,10,9,12,3,14,15,16,17,18,17,20,0,22,23,24,0,26,27,28};
    for (int j = 0; j <= 30; ++j) {
        const auto key = [&](uint32_t row, float t) {
            const auto read = [&](unsigned n) {
                auto r = st.rows+n*128+j*4;
                return Four{r[0]/32767.f,r[1]/32767.f,r[2]/32767.f,r[3]/32767.f};
            };
            unsigned n = row & 0x1ffffu;
            return lerp(read(n),read(n+1-(row>>17)),t,j<30);
        };
        Four q = key(a.row,a.part);
        if (a.over > 0) q = lerp(q,key(a.next,a.more),a.over,j<30);
        if (j == 30) {
            const auto tail = base+35*16;
            out.hips = {2*q.x*tail[0],(tail[1]+(2*q.y-tail[1])*l.legs)*tail[0],2*q.z*tail[0],0};
            break;
        }
        out.turn[j] = q;
        const int u = parent[j];
        const float* d = base+j*16, *f = fat+u*16;
        float leg = u==22 || u==23 || u==26 || u==27 ? l.legs : 1.f;
        out.off[j] = {d[0]*(1+f[0]*l.build)*leg,d[1]*(1+f[1]*l.build),d[2]*(1+f[2]*l.build),0};
    }
    out.scale = l.tall*434;
    out.lift = l.shape[0];
    return true;
}
