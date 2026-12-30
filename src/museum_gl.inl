// Drawing the gallery. Included by rock.cpp's pass and by the offline viewer (tools/museumview.cpp): needs g, compile(), load().
// Three small programs of its own; nothing of the town's.
#include <atomic>
#include <memory>
#include <thread>
struct MuseumPass {
    struct Range { int first = 0, count = 0; };
    static constexpr int kLabels = museum::Regions + museum::kThings;
    struct Stock {                                       // made on a worker thread, taken over in one piece
        std::vector<kit::Vertex> data;
        Range label[kLabels];
        Range part[3][museum::Parts], relic[3][museum::Regions][2], thing[3][museum::kThings][museum::kParts];
        bool clear[3][museum::kThings][museum::kParts]{};               // glass or water: drawn last
        std::vector<uint32_t> plates[2], sheet[2][museum::kThings], hide;
        std::vector<uint8_t> hung;                       // the paintings' file as it is
        std::atomic<bool> ready{false};
    };
    static constexpr int kLamps = 18, kFeet = 24, kLimbs = 7;
    std::shared_ptr<Stock> stock;
    Range part[3][museum::Parts], relics[3][museum::Regions][2], things[3][museum::kThings][museum::kParts];
    Range label[kLabels];
    int layer[museum::kThings] = {}, hidden = 0;         // each one's sheet; the dragon's
    bool clear[3][museum::kThings][museum::kParts]{};
    GLuint vao = 0, buffer = 0, papers = 0, canvases = 0, program = 0, shell = 0, dummy = 0;
    bool asked = false, up = false, bad = false, korean = false, painted = false;
    int layers = 0;
    struct At { GLint rows, projection, model, look, lamp, hue, ambient, paper, limbs, feet; } a{}, b{};
    // this frame
    float lamp[kLamps][4]{}, hue[kLamps][4]{}, limb[2 * kLimbs][4]{}, foot[kFeet][4]{};
    int lamps = 0, limbs = 0, feet = 0;
    float time = 0;

    static void make(Stock& s) {
        const auto keep = [&](const kit::Mesh& m) {
            const Range r{int(s.data.size()), int(m.i.size())};
            for (const uint32_t k : m.i) s.data.push_back(m.v[k]);
            return r;
        };
        for (int lod = 0; lod < 3; ++lod) {
            for (int p = 0; p < museum::Parts; ++p) { kit::Mesh m; museum::furnish(museum::Part(p), lod, m); s.part[lod][p] = keep(m); }
            for (int r = 0; r < museum::Regions; ++r) for (int p = 0; p < 2; ++p) {
                kit::Mesh m; museum::relic(r, p, lod, m); s.relic[lod][r][p] = keep(m);
            }
            for (int t = 0; t < museum::kThings; ++t) for (int p = 0; p < museum::thing(t).parts; ++p) {
                kit::Mesh m; museum::thing(t).make(p, lod, m); s.thing[lod][t][p] = keep(m);
                for (const auto& q : m.v) if (q.k[2] == kit::GLASS || q.k[2] == museum::WATER) { s.clear[lod][t][p] = true; break; }
            }
        }
        for (int k = 0; k < kLabels; ++k) {              // each plate its own cell of the sheet
            kit::Mesh m;
            const float u = float(k % 4) * .25f, w = float(k / 4) * .125f;
            m.with({0xd8ab58, .44f, 1, kit::PRINT}).sheet(-74, -37, 74, 37, 4.3f, u, w, u + .25f, w + .125f);
            s.label[k] = keep(m);
        }
        for (int ko = 0; ko < 2; ++ko) {
            { paint::Canvas c(museum::kPlatesW, museum::kPlatesH); museum::plates(c, ko != 0); s.plates[ko] = c.rgba(); }
            for (int t = 0; t < museum::kThings; ++t) if (museum::thing(t).paint) {
                paint::Canvas c(1024, 1024); museum::thing(t).paint(c, ko != 0); s.sheet[ko][t] = c.rgba();
            }
        }
        s.hide.assign(1024 * 1024, 0);
        museum::hide(s.hide.data());
        s.ready.store(true, std::memory_order_release);
    }
    // Ask early (as Home is loaded): by the time she stands at the door everything has been made.
    void ask(bool wait = false, const std::wstring& pictures = {}, void (*report)(const char*, ...) = nullptr) {
        if (!asked) {
            asked = true;
            stock = std::make_shared<Stock>();
            auto s = stock;
            std::thread([s, pictures, report] {
                FILE* f = nullptr;
                if (!pictures.empty() && !_wfopen_s(&f, pictures.c_str(), L"rb")) {
                    fseek(f, 0, SEEK_END);
                    const long n = ftell(f);
                    constexpr long limit = 64 << 20; // JOY net
                    if (n > 20 && n < limit) { s->hung.resize(size_t(n)); fseek(f, 0, SEEK_SET); s->hung.resize(fread(s->hung.data(), 1, size_t(n), f)); }
                    if (report && (n <= 20 || n >= limit || s->hung.size() != size_t(n))) report("museum.mus refused (%ld bytes, limit %ld bytes)", n, limit);
                    fclose(f);
                }
                make(*s);
            }).detach();
        }
        while (wait && stock && !stock->ready.load(std::memory_order_acquire)) std::this_thread::yield();
    }
    GLuint link(const char* vs, const char* fs, const char* name) {
        GLuint v = compile(GL_VERTEX_SHADER, vs, name, 0), f = compile(GL_FRAGMENT_SHADER, fs, name, 0);
        if (!v || !f) { if (v) g.DeleteShader(v); if (f) g.DeleteShader(f); return 0; }
        const GLuint q = g.CreateProgram();
        g.AttachShader(q, v); g.AttachShader(q, f); g.LinkProgram(q);
        g.DeleteShader(v); g.DeleteShader(f);
        GLint ok = 0;
        g.GetProgramiv(q, GL_LINK_STATUS, &ok);
        if (!ok) { g.DeleteProgram(q); return 0; }
        return q;
    }
    static At places(GLuint q) {
        const auto u = [&](const char* n) { return g.GetUniformLocation(q, n); };
        return {u("rows"), u("projection"), u("model"), u("look"), u("lamp[0]"), u("hue[0]"), u("ambient"), u("paper"), u("limb[0]"), u("foot[0]")};
    }
    bool programs() {
        static const char* common = R"GLSL(
uniform vec4 lamp[18], hue[18], look, ambient[3];
// A lamp under its shade: how much of it comes to p, and from where.
vec3 comes(int i, vec3 p, out vec3 l) {
    vec3 d = lamp[i].xyz - p;
    float r2 = dot(d, d), r = sqrt(r2);
    l = d / r;
    float cone = smoothstep(.22, .80, -l.y), end = max(0., 1. - pow(r / lamp[i].w, 4.));
    return hue[i].rgb * (cone * end * end / (1. + r2 / 384400.));
}
float hash(vec3 p) { p = fract(p * vec3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float noise(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f *= f * (3. - 2. * f);
    vec2 e = vec2(0, 1);
    return mix(mix(mix(hash(i), hash(i + e.yxx), f.x), mix(hash(i + e.xyx), hash(i + e.yyx), f.x), f.y),
               mix(mix(hash(i + e.xxy), hash(i + e.yxy), f.x), mix(hash(i + e.xyy), hash(i + e.yyy), f.x), f.y), f.z);
}
// The game's picture encodes what it is given (GL_FRAMEBUFFER_SRGB); a plain one wants it encoded. ambient[1].w: 1 for the first.
vec3 coded(vec3 c) { return ambient[1].w > .5 ? c : pow(c, vec3(1. / 2.2)); }
vec3 shown(vec3 c) { c = max(c, 0.); return coded(c * (1. + c * .11) / (1. + c * .62)); }
)GLSL";
        static const char* vs = R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 colour;
layout(location=4) in vec4 material;
uniform vec4 rows[3], model[3];
uniform mat4 projection;
out vec3 world, N, C, P, M;
out vec4 K;
out vec2 st;
void main() {
    P = point; C = colour * colour; K = material; st = uv; M = norm;
    world = vec3(dot(model[0], vec4(point, 1.)), dot(model[1], vec4(point, 1.)), dot(model[2], vec4(point, 1.)));
    N = vec3(dot(model[0].xyz, norm), dot(model[1].xyz, norm), dot(model[2].xyz, norm));
    vec3 e = world - vec3(rows[0].w, rows[1].w, rows[2].w);
    gl_Position = projection * vec4(dot(rows[0].xyz, e), dot(rows[1].xyz, e), dot(rows[2].xyz, e), 1.);
}
)GLSL";
        static const char* fs = R"GLSL(
in vec3 world, N, C, P, M;
in vec4 K;
in vec2 st;
out vec4 frag;
uniform vec4 rows[3];
uniform sampler2DArray paper;
// What a polished thing sees of the room: gilt coffers above, dark red walls over oak, a chequered floor, its lamps.
vec3 around(vec3 r, float rough) {
    float up = -r.y;
    vec3 wall = mix(vec3(.115, .042, .034), vec3(.20, .085, .032), smoothstep(.05, -.25, up));
    vec3 roof = vec3(.50, .29, .095) * (.62 + .38 * smoothstep(-.2, .4, cos(r.x / max(up, .08) * 5.) * cos(r.z / max(up, .08) * 5.)) * (1. - rough));
    vec3 ground = mix(vec3(.05), vec3(.27, .25, .22), .5 + .5 * clamp(sin(r.x / min(up, -.08) * 4.) * sin(r.z / min(up, -.08) * 4.) * 3., -1., 1.) * (1. - rough) * (1. - rough));
    vec3 c = mix(wall, roof, smoothstep(.32 - rough * .3, .52 + rough * .4, up));
    return mix(c, ground, smoothstep(.22 - rough * .2, .42 + rough * .4, -up)) * ambient[1].rgb;
}
void main() {
    vec3 eye = vec3(rows[0].w, rows[1].w, rows[2].w), v = normalize(eye - world), n = normalize(N);
    if (dot(n, v) < 0.) n = -n;
    int kind = int(K.z * 255. + .5);
    float rough = K.x, metal = K.y, open = K.w;
    vec3 base = C;
    if (kind == 6) {                                                     // LAMP
        frag = vec4(shown(base * look.y * (1.1 + .5 * max(0., dot(n, v)))), 1.);
        return;
    }
    if (kind == 9) {                                                     // PRINT
        vec4 t = texture(paper, vec3(st, look.z));
        if (look.w > 1.5) {                                              // scraped hide: its colours are the lamp's behind it
            if (t.a < .5) discard;
            vec3 dye = t.rgb / max(t.a, .01);
            float lie = .75 + .5 * noise(P * .09);
            frag = vec4(shown(dye * dye * (look.y * lie * .55 + (ambient[0].rgb + ambient[2].rgb) * .35)), 1.);
            return;
        }
        base = look.w > .5 ? t.rgb * t.rgb : mix(base, t.rgb * t.rgb, t.a);
        if (look.w <= .5) { metal *= 1. - t.a; rough = mix(rough, .75, t.a * .6); }
        else {                                                           // a varnished canvas
            float weave = sin(P.x * 1.9) * sin(P.y * 1.9);
            rough = .34 + .05 * weave;
            n = normalize(n + (noise(P * .06) - .5) * .05 * vec3(dFdx(world.x) == 0. ? 0. : 1., 1., 1.));
        }
    }
    float fine = hash(floor(P * 1.7)), near = clamp(2.4 - length(eye - world) / 700., 0., 1.);
    if (kind == 12) {                                                    // WOOD
        vec3 q = abs(M.y) > .7 ? P.zxy : P.yxz;                          // along x: the length of the board
        float ring = noise(vec3(q.x * .006, q.y * .055, q.z * .055) + C * 9.), fibre = noise(vec3(q.x * .02, q.y * .9, q.z * .9));
        float vein = smoothstep(.35, .75, fract(ring * 5. + .25 * fibre));
        float pore = smoothstep(.72, .95, noise(vec3(q.x * .05, q.y * 1.7, q.z * 1.7))) * near;
        base *= (.66 + .55 * vein) * (.86 + .28 * fibre) * (1. - .45 * pore);
        rough = clamp(rough + .16 * pore - .05 * vein, .1, 1.);
    } else if (kind == 3) {                                              // STONE
        float big = noise(P * .035), small = noise(P * .31), pit = smoothstep(.70, .9, noise(P * .55 + 7.));
        base *= (.72 + .42 * big) * (.80 + .4 * small) * (1. - .5 * pit) * (1. + .22 * near * (fine - .5));
        n = normalize(n + .16 * vec3(noise(P * .4) - .5, noise(P * .4 + 31.) - .5, noise(P * .4 + 77.) - .5) * near);
    } else if (kind == 10) {                                             // CAST
        float big = noise(P * .045), small = noise(P * .24);
        float hollow = 1. - smoothstep(.25, .85, open * (.55 + .6 * small));
        base = mix(base * (.78 + .34 * big), base * vec3(.16, .15, .10) + vec3(.004, .010, .008), hollow * .85);
        rough = clamp(rough + .28 * hollow + .16 * (small - .5), .06, 1.);
        n = normalize(n + .20 * vec3(noise(P * .11) - .5, noise(P * .11 + 31.) - .5, noise(P * .11 + 77.) - .5));
    } else if (kind == 7) {                                              // BRUSHED
        rough += .12 * (hash(vec3(floor(P.y * 3.), 1, 2)) - .5);
    } else if (kind == 13) {                                             // CLOTH
        float weave = .5 + .5 * sin(P.x * 2.3) * sin(P.y * 2.3 + P.z * 2.1);
        base *= mix(1., .82 + .3 * weave, near) * (.86 + .28 * noise(P * .02));
    } else if (kind == 1) base *= .9 + .2 * noise(P * .12);              // PAPER
    else if (metal > .5) {                                               // handled metal: bright on the edges, brown in between
        float hand = noise(P * .06);
        base *= .74 + .36 * hand;
        rough = clamp(rough + .22 * (hand - .4), .05, 1.);
    }
    float dn = max(dot(n, v), .02), rim = pow(1. - dn, 5.);
    vec3 r = reflect(-v, n), spec = mix(vec3(.042), base, metal), dye = base * (1. - metal);
    vec3 lit = dye * mix(ambient[2].rgb, ambient[0].rgb, .5 - .5 * n.y) * open;
    if (kind == 9 && look.w > .5) lit += dye * vec3(.21, .20, .185);          // (a canvas far from its lamp is still a picture)
    vec3 shine = around(r, rough) * mix(spec, vec3(1.), rim * (1. - rough) * (kind == 13 ? 0. : .7)) * (1. - rough * .72) * mix(.35, 1., open);
    shine += spec * metal * mix(ambient[2].rgb, ambient[0].rgb, .5 - .5 * n.y) * (.35 + .9 * rough) * open;
    float a2 = max(rough * rough, .0025); a2 *= a2;
    vec3 through = vec3(0.);
    for (int i = 0; i < int(ambient[0].w); ++i) {
        vec3 l, e = comes(i, world, l);
        if (e.r + e.g <= .0015) continue;
        float nl = dot(n, l), wrap = kind == 13 ? .35 : kind == 11 ? .5 : look.w > .5 ? .22 : 0.;
        float k = max(0., (nl + wrap) / (1. + wrap));
        if (kind == 11 || kind == 13) through += base * e * (kind == 11 ? .55 : .16) * pow(max(0., dot(-v, l) * .5 + .5), 2.);
        vec3 h = normalize(l + v);
        float nh = max(dot(n, h), 0.), q = nh * nh * (a2 - 1.) + 1., lh = max(dot(l, h), 0.);
        float ggx = a2 / (3.14159 * q * q), vis = .25 / mix(lh * lh, 1., a2 * .5 + .1);
        vec3 fr = spec + (1. - spec) * pow(1. - lh, 5.);
        lit += dye * e * k * mix(.55, 1., open) + spec * metal * e * k * rough * .55 * open;
        shine += fr * min(ggx * vis, 26.) * e * max(0., nl) * mix(.3, 1., open) * .8;
    }
    if (kind == 2 || kind == 4) {                                        // GLASS, WATER
        if (kind == 4) {
            float t = look.x;
            n = normalize(n + .10 * vec3(noise(vec3(P.xz * .05, t * .5)) - .5, 0., noise(vec3(P.zx * .05 + 9., t * .5)) - .5));
            r = reflect(-v, n);
        }
        vec3 mirror = around(r, .02) + shine * .55;
        float f = .035 + .96 * rim, tint = 1. - min(min(base.r, base.g), base.b);
        float dusty = kind == 2 ? .012 * smoothstep(.35, .8, noise(P * .035)) : .0;
        float alpha = clamp(f + tint * (kind == 4 ? .8 : .55) + dusty, 0., 1.);
        vec3 c = mirror * f * 1.6 + base * (lit + .02) * tint + dusty * vec3(.9);
        frag = vec4(shown(c / max(alpha, .02)), alpha);
        return;
    }
    frag = vec4(shown(lit + shine + through), 1.);
}
)GLSL";
        // The room itself is the game's. This pass lays the evening over it: what the lamps leave dark gets darker, their pools
        // brighter; the stands stand on the floor, and she throws a shadow. Blended as twice the product of the two.
        static const char* svs = R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
uniform vec4 rows[3];
uniform mat4 projection;
out vec3 world;
flat out vec3 N;
void main() {
    world = point; N = norm;
    vec3 e = point - vec3(rows[0].w, rows[1].w, rows[2].w);
    gl_Position = projection * vec4(dot(rows[0].xyz, e), dot(rows[1].xyz, e), dot(rows[2].xyz, e), 1.);
}
)GLSL";
        static const char* sfs = R"GLSL(
in vec3 world;
flat in vec3 N;
out vec4 frag;
uniform vec4 rows[3], limb[14], foot[24];
float limbs(vec3 p, vec3 l, float reach) {
    float s = 1.;
    for (int i = 0; i < int(look.z); ++i) {
        vec3 a = limb[2 * i].xyz, ab = limb[2 * i + 1].xyz - a, ap = p - a;
        float r = limb[2 * i].w, bb = dot(ab, ab), bl = dot(ab, l), al = dot(ap, l), ba = dot(ab, ap), q = bb - bl * bl;
        float t = q < 1. ? 0. : clamp((ba - al * bl) / q, 0., 1.), d = max(0., dot(a + ab * t - p, l));
        t = clamp(dot(p + l * d - a, ab) / max(bb, 1.), 0., 1.);
        d = clamp(dot(a + ab * t - p, l), 0., reach);
        float gap = length(p + l * d - a - ab * t) - r, soft = 4. + d * .055;
        s = min(s, smoothstep(-soft * .55, soft, gap));
    }
    return s;
}
void main() {
    vec3 eye = vec3(rows[0].w, rows[1].w, rows[2].w), v = normalize(eye - world), n = normalize(N), light = ambient[0].rgb;
    bool ground = n.y < -.5;
    vec3 r = reflect(-v, n);
    for (int i = 0; i < int(ambient[0].w); ++i) {
        vec3 l, e = comes(i, world, l);
        if (e.r <= .002) continue;
        float s = length(lamp[i].xyz - world) < 3400. ? limbs(world, l, length(lamp[i].xyz - world)) : 1.;
        float gloss = ground ? pow(max(0., dot(r, l)), 46.) * 1.5 + pow(max(0., dot(r, l)), 9.) * .28 : 0.;
        light += e * s * (max(0., dot(n, l)) * 1.5 + gloss);
    }
    if (ground) {
        float ao = 1.;
        for (int i = 0; i < int(look.w); ++i) {
            vec2 d = abs(world.xz - foot[i].xy) - foot[i].zw;
            float o = length(max(d, 0.));
            ao *= 1. - .62 * exp(-o / 46.) - .16 * exp(-o / 200.);
        }
        light *= ao;
    }
    frag = vec4(coded(light) * .5 * look.y + (1. - look.y) * .5, 1.);
}
)GLSL";
        program = link(vs, (std::string("#version 330 core\n") + common + fs).c_str(), "Gallery");
        shell = link(svs, (std::string("#version 330 core\n") + common + sfs).c_str(), "Gallery light");
        if (!program || !shell) return false;
        a = places(program); b = places(shell);
        return true;
    }
    // The room's six sides with the doorway left out, a little before the game's own faces; 30 units clear the panelling.
    static std::vector<kit::Vertex> room() {
        kit::Mesh m;
        using kit::V3;
        const float x0 = museum::kX0 + 33, x1 = museum::kX1 - 33, z0 = museum::kZ0 + 33, z1 = museum::kZ1 - 33, f = museum::kFloor - 2, t = museum::kTop + 4;
        const float d = 43 * 1024, h = -2304, e = 47 * 1024;             // the doorway's western jamb, its lintel, the library
        const auto quad = [&](V3 a, V3 b, V3 c, V3 q, V3 n) {
            const uint32_t k = m.vertex(a, n); m.vertex(b, n); m.vertex(c, n); m.vertex(q, n); m.face(k, k + 1, k + 2, k + 3);
        };
        quad({x0, f, z0}, {x1, f, z0}, {x1, f, z1 + 33}, {x0, f, z1 + 33}, {0, -1, 0});
        quad({x0, t, z0}, {x1, t, z0}, {x1, t, z1}, {x0, t, z1}, {0, 1, 0});
        quad({x0, f, z0}, {x1, f, z0}, {x1, t, z0}, {x0, t, z0}, {0, 0, 1});
        quad({x0, f, z0}, {x0, f, z1}, {x0, t, z1}, {x0, t, z0}, {1, 0, 0});
        quad({x1, f, z0}, {x1, f, z1}, {x1, t, z1}, {x1, t, z0}, {-1, 0, 0});
        quad({x0, f, z1}, {d, f, z1}, {d, t, z1}, {x0, t, z1}, {0, 0, -1});
        quad({d, h, z1}, {x1, h, z1}, {x1, t, z1}, {d, t, z1}, {0, 0, -1});
        quad({d, f, z1 + 33}, {x1, f, z1 + 33}, {x1, f, e}, {d, f, e}, {0, -1, 0});
        std::vector<kit::Vertex> out;
        for (const uint32_t k : m.i) out.push_back(m.v[k]);
        return out;
    }
    Range sides;
    // True when everything is on the card. Restores nothing: the caller has kept the bindings of the unit in use.
    bool begin(bool ko) {
        if (bad) return false;
        ask();
        if (!up) {
            if (!stock->ready.load(std::memory_order_acquire)) return false;
            if (!programs()) { bad = true; return false; }
            memcpy(part, stock->part, sizeof part); memcpy(label, stock->label, sizeof label); memcpy(relics, stock->relic, sizeof relics); memcpy(things, stock->thing, sizeof things);
            memcpy(clear, stock->clear, sizeof clear);
            const auto walls = room();
            sides = {int(stock->data.size()), int(walls.size())};
            stock->data.insert(stock->data.end(), walls.begin(), walls.end());
            GLint kept = 0;
            g.GetIntegerv(0x8894, &kept);
            g.GenVertexArrays(1, &vao); g.BindVertexArray(vao);
            g.GenBuffers(1, &buffer); g.BindBuffer(0x8892, buffer);
            g.BufferData(0x8892, ptrdiff_t(stock->data.size() * sizeof(kit::Vertex)), stock->data.data(), 0x88e4);
            const auto attribute = [](GLuint k, int size, GLenum type, int norm, size_t offset) {
                g.EnableVertexAttribArray(k);
                g.VertexAttribPointer(k, size, type, GLboolean(norm), sizeof(kit::Vertex), reinterpret_cast<void*>(offset));
            };
            attribute(0, 3, 0x1406, 0, 0); attribute(1, 3, 0x1400, 1, 12); attribute(2, 2, 0x1406, 0, 16);
            attribute(3, 3, 0x1401, 1, 24); attribute(4, 4, 0x1401, 1, 28);
            g.BindBuffer(0x8892, GLuint(kept));
            std::vector<kit::Vertex>().swap(stock->data);
            layers = 1;
            for (int t = 0; t < museum::kThings; ++t) layer[t] = museum::thing(t).paint ? layers++ : 0;
            hidden = layers++;
            up = true;
            if (!stock->hung.empty()) hang(stock->hung);
            std::vector<uint8_t>().swap(stock->hung);
        }
        if (!painted || ko != korean) {
            korean = ko; painted = true;
            if (!papers) {
                g.GenTextures(1, &papers);
                g.BindTexture(0x8C1A, papers);
                for (int l = 0; l <= 10; ++l)
                    g.TexImage3D(0x8C1A, l, 0x8C43, 1024 >> l, 1024 >> l, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                g.TexParameteri(0x8C1A, 0x2801, 0x2703); g.TexParameteri(0x8C1A, 0x2800, 0x2601);
                g.TexParameteri(0x8C1A, 0x2802, 0x812f); g.TexParameteri(0x8C1A, 0x2803, 0x812f);
                g.TexParameteri(0x8C1A, 0x813D, 10);
            } else g.BindTexture(0x8C1A, papers);
            const auto put = [&](int l, const std::vector<uint32_t>& px) {
                if (px.size() == 1024 * 1024) g.TexSubImage3D(0x8C1A, 0, 0, 0, l, 1024, 1024, 1, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            };
            put(0, stock->plates[ko]);
            for (int t = 0; t < museum::kThings; ++t) if (layer[t]) put(layer[t], stock->sheet[ko][t]);
            put(hidden, stock->hide);
            if (g.GenerateMipmap) g.GenerateMipmap(0x8C1A);
        }
        g.BindVertexArray(vao);                          // in every frame: the game has had its own in between
        return true;
    }
    // The fourteen paintings: MUSE, width, height, levels, layers, then DXT1, layer by layer.
    bool hang(const std::vector<uint8_t>& file) {
        uint32_t h[5] = {};
        if (file.size() > 20) memcpy(h, file.data(), 20);
        bool ok = h[0] == 0x4553554D && h[1] <= 4096 && h[2] <= 4096 && h[3] <= 13 && h[4] == museum::Regions;
        size_t one = 0;
        const auto bytes = [&](uint32_t l) { return size_t(((std::max)(1u, h[1] >> l) + 3) / 4) * (((std::max)(1u, h[2] >> l) + 3) / 4) * 8; };
        if (ok) { for (uint32_t l = 0; l < h[3]; ++l) one += bytes(l); ok = file.size() == one * h[4] + 20; }
        const uint8_t* const all = file.data() + 20;
        if (!ok) return false;
        using Upload = void(RK_API*)(GLenum, GLint, GLenum, GLsizei, GLsizei, GLsizei, GLint, GLsizei, const void*);
        static Upload upload = nullptr;
        if (!upload && !load(upload, "glCompressedTexImage3D")) return false;
        g.GenTextures(1, &canvases);
        g.BindTexture(0x8C1A, canvases);
        size_t from = 0;
        std::vector<uint8_t> level;
        for (uint32_t l = 0; l < h[3]; ++l) {
            const size_t n = bytes(l);
            level.resize(n * h[4]);
            for (uint32_t k = 0; k < h[4]; ++k) memcpy(level.data() + n * k, all + one * k + from, n);
            upload(0x8C1A, GLint(l), 0x8C4C, GLsizei((std::max)(1u, h[1] >> l)), GLsizei((std::max)(1u, h[2] >> l)), GLsizei(h[4]), 0, GLsizei(level.size()), level.data());
            from += n;
        }
        g.TexParameteri(0x8C1A, 0x2801, 0x2703); g.TexParameteri(0x8C1A, 0x2800, 0x2601);
        g.TexParameteri(0x8C1A, 0x2802, 0x812f); g.TexParameteri(0x8C1A, 0x2803, 0x812f);
        g.TexParameteri(0x8C1A, 0x813D, GLint(h[3] - 1));
        return true;
    }

    void light(kit::V3 at, float reach, float r, float gg, float bb) {
        if (lamps >= kLamps) return;
        const float p[4] = {at.x, at.y, at.z, reach}, c[4] = {r, gg, bb, 0};
        memcpy(lamp[lamps], p, sizeof p); memcpy(hue[lamps++], c, sizeof c);
    }
    void tread(float x, float z, float w, float d) {
        if (feet >= kFeet) return;
        const float p[4] = {x, z, w, d};
        memcpy(foot[feet++], p, sizeof p);
    }
    void body(kit::V3 p, kit::V3 q, float r) {
        if (limbs >= kLimbs) return;
        const float x[8] = {p.x, p.y, p.z, r, q.x, q.y, q.z, 0};
        memcpy(limb[2 * limbs++], x, sizeof x);
    }
    void frame() { lamps = limbs = feet = 0; }
    // even: how light the room is where no lamp reaches (1 = as the game has it).
    void set(const float* rows, const float* proj, float even) {
        const float amb[12] = {even * 1.04f, even * .97f, even * .90f, float(lamps), even * 1.25f, even * 1.15f, even * 1.05f, g.IsEnabled(0x8DB9) ? 1.f : 0.f,
            even * .52f, even * .42f, even * .34f, 0};
        for (const GLuint q : {program, shell}) {
            const At& u = q == program ? a : b;
            g.ProgramUniform4fv(q, u.rows, 3, rows);
            g.ProgramUniformMatrix4fv(q, u.projection, 1, 0, proj);
            g.ProgramUniform4fv(q, u.ambient, 3, amb);
            g.ProgramUniform4fv(q, u.lamp, kLamps, lamp[0]);
            g.ProgramUniform4fv(q, u.hue, kLamps, hue[0]);
        }
        const GLint unit = 7;
        g.ProgramUniform1iv(program, a.paper, 1, &unit);
        g.ProgramUniform4fv(shell, b.limbs, 2 * kLimbs, limb[0]);
        g.ProgramUniform4fv(shell, b.feet, kFeet, foot[0]);
    }
    void evening(float much) {                           // blend: DST_COLOR, SRC_COLOR
        const float l[4] = {time, much, float(limbs), float(feet)};
        g.UseProgram(shell);
        g.ProgramUniform4fv(shell, b.look, 1, l);
        g.DrawArraysInstanced(GL_TRIANGLES, sides.first, sides.count, 1);
        g.UseProgram(program);
    }
    void piece(const Range& r, const kit::Mat& m, float glow = 1, int sheet = 0, float canvas = 0) {
        if (!r.count) return;
        const float rows[] = {m.m[0][0], m.m[0][1], m.m[0][2], m.t.x, m.m[1][0], m.m[1][1], m.m[1][2], m.t.y, m.m[2][0], m.m[2][1], m.m[2][2], m.t.z};
        const float l[4] = {time, glow, float(sheet), canvas};
        g.ProgramUniform4fv(program, a.model, 3, rows);
        g.ProgramUniform4fv(program, a.look, 1, l);
        g.DrawArraysInstanced(GL_TRIANGLES, r.first, r.count, 1);
    }
};
