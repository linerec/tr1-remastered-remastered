// Included by src/rock.cpp (Part 1 after home_snow.inl; Part 2 with VEH_GL_PART2 after home_ocean.inl).
// Note: vehicle_render.h is included at global scope at the top of src/rock.cpp so all channels resolve
// cleanly to ::trmod::veh_rt with external linkage (never inside the anonymous namespace).
// 1. Per-instance vehicle shader injection (uVehTint, uVehRoofTint, uVehRimTint, uVehDent[6], uVehScorch, uVehMask)
//    injected PRE-FOG, qualified strictly to Shader 14 solid paint (and Shader 3 solid metal for rims),
//    with zero-lock active_draw() fast path and immediate neutral reset after EVERY draw.
// 2. Single-batch pre-bloom VehicleFxPass (<= 256 smoke/steam/flame/fireball/spark billboards,
//    <= 192 skid quads, <= 32 petrol slick nodes) with GL_DEPTH_TEST save/enable/restore and optional
//    VFX/fx_{flame,smoke,scorch}.dds textures (clean procedural fallback if textures are absent).

#ifndef VEH_GL_PART2
namespace veh_gl {

struct Uniforms {
    GLint tint      = -1; // uVehTint (rgb, active)
    GLint roof      = -1; // uVehRoofTint (rgb, active)
    GLint rim       = -1; // uVehRimTint (rgb, active)
    GLint scorch    = -1; // uVehScorch (scorch, fire_intensity, 0, 0)
    GLint mask      = -1; // uVehMask (lo16, hi16, dent_count, active)
    GLint anchor    = -1; // uVehAnchor (x, y, z, max_err)
    GLint dent      = -1; // uVehDent[0] (6 vec4s)
    GLint door_mask = -1; // uVehDoorMask (bitmask of currently open side doors)
    GLint trim      = -1; // uVehTrim (bot_abs_x, bot_y, top_abs_x, top_y)

    void locate(GLuint q) {
        tint      = g.GetUniformLocation(q, "uVehTint");
        roof      = g.GetUniformLocation(q, "uVehRoofTint");
        rim       = g.GetUniformLocation(q, "uVehRimTint");
        scorch    = g.GetUniformLocation(q, "uVehScorch");
        mask      = g.GetUniformLocation(q, "uVehMask");
        anchor    = g.GetUniformLocation(q, "uVehAnchor");
        dent      = g.GetUniformLocation(q, "uVehDent[0]");
        door_mask = g.GetUniformLocation(q, "uVehDoorMask");
        trim      = g.GetUniformLocation(q, "uVehTrim");
    }
};

// Inject bind-space dent deformation (masked strictly to body_bone_mask) and PRE-FOG UV-quadrant tinting / scorch
// into skinned actor shaders inside build_fog_copy().
inline void inject_vehicle_shader(std::string& vs, std::string& fs) {
    const char* decl = "vec4 coord = vec4(aCoord, 1.0);";
    const size_t p = vs.find(decl);
    const size_t a = vs.find("void main(");
    const size_t ao = fs.find("out vec4 fragColor;");
    if (p == std::string::npos || a == std::string::npos || ao == std::string::npos ||
        vs.find("uJoints[", p) == std::string::npos || vs.find("aLight", p) == std::string::npos ||
        fs.find("vTexCoord") == std::string::npos) {
        return;
    }

    vs.insert(p + std::strlen(decl), R"GLSL(
    rkVeh = vec4(0.0);
    rkVehTrim = vec3(0.0);
    if (uVehMask.w > 0.5) {
        vec3 vanc = vec3(uJoints[0].w, uJoints[1].w, uJoints[2].w) +
                    vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
        vec3 vdiff = vanc - uVehAnchor.xyz;
        if (length(vdiff.xz) < uVehAnchor.w && abs(vdiff.y) < 900.0) {
            int vb = int(aLight.x + 0.5);
            uint vlo = uint(uVehMask.x + 0.5);
            uint vhi = uint(uVehMask.y + 0.5);
            uint vbit = (vb >= 0 && vb < 16) ? ((vlo >> uint(vb)) & 1u)
                      : (vb >= 16 && vb < 32) ? ((vhi >> uint(vb - 16)) & 1u) : 0u;
            uint vdm = uint(uVehDoorMask.x + 0.5);
            float vtrim = (vb >= 0 && vb < 20 && ((vdm >> uint(vb)) & 1u) != 0u) ? 1.0 : 0.0;
            rkVehTrim = vec3(abs(aCoord.x), aCoord.y, vtrim);
            rkVeh.x = 1.0;
            rkVeh.y = float(vbit);
            rkVeh.z = (vb >= 2 && vb <= 9 && vbit == 0u) ? 1.0 : 0.0;
            if (vbit != 0u) {
                int nd = int(uVehMask.z + 0.5);
                float dsum = 0.0;
                for (int di = 0; di < 6; ++di) {
                    if (di >= nd) break;
                    vec4 dt = uVehDent[di];
                    vec3 tov = coord.xyz - dt.xyz;
                    float dist = length(tov);
                    float w = (1.0 - smoothstep(45.0, 260.0, dist)) * dt.w;
                    if (w > 0.001) {
                        vec3 inward = normalize(-coord.xyz + vec3(0.0, -240.0, 0.0));
                        coord.xyz += inward * (w * 42.0);
                        dsum = max(dsum, w);
                    }
                }
                rkVeh.w = clamp(dsum, 0.0, 1.0);
            }
        }
    }
)GLSL");

    vs.insert(a,
              "uniform vec4 uVehMask;\n"
              "uniform vec4 uVehAnchor;\n"
              "uniform vec4 uVehDent[6];\n"
              "uniform vec4 uVehDoorMask;\n"
              "out vec4 rkVeh;\n"
              "out vec3 rkVehTrim;\n");

    const char* helper = R"GLSL(
uniform vec4 uVehTint;
uniform vec4 uVehRoofTint;
uniform vec4 uVehRimTint;
uniform vec4 uVehScorch;
uniform vec4 uVehTrim;
in vec4 rkVeh;
in vec3 rkVehTrim;
vec3 rk_veh_tint(vec3 col) {
    if (rkVeh.x <= 0.5) return col;
    if (rkVehTrim.z > 0.5 && uVehTrim.x > 0.5) {
        if ((rkVehTrim.y > uVehTrim.y && rkVehTrim.x < uVehTrim.x) ||
            (uVehTrim.z > 0.5 && rkVehTrim.y < uVehTrim.w && rkVehTrim.x < uVehTrim.z)) discard;
    }
    vec2 q = fract(vTexCoord.xy);
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    if (rkVeh.y > 0.5) {
        if (q.x < 0.5 && q.y < 0.5 && uVehTint.w > 0.5) {
            col = mix(col, vec3(lum) * uVehTint.rgb * 1.48, 0.88);
        } else if (q.x >= 0.5 && q.y < 0.5 && uVehRoofTint.w > 0.5) {
            col = mix(col, vec3(lum) * uVehRoofTint.rgb * 1.48, 0.88);
        }
        if (rkVeh.w > 0.02) {
            col = mix(col, vec3(0.28, 0.27, 0.26) * (0.4 + lum), rkVeh.w * 0.55);
        }
    } else if (rkVeh.z > 0.5 && q.x < 0.5 && q.y < 0.5 && uVehRimTint.w > 0.5) {
        col = mix(col, vec3(lum) * uVehRimTint.rgb * 1.45, 0.85);
    }
    if (uVehScorch.x > 0.01) {
        col *= mix(1.0, 0.14, clamp(uVehScorch.x, 0.0, 1.0));
    }
    return col;
}
vec4 rk_veh_glass(vec4 d) {
    if (uVehScorch.z <= 0.01 || d.w >= 0.92) return d;
    vec2 q = fract(vTexCoord.xy);
    if (q.y >= 0.5) return d;
    d.w *= uVehScorch.z;
    if (uVehScorch.w > 0.5) d.xyz *= uVehScorch.z;
    else d.xyz *= 0.88;
    return d;
}
)GLSL";

    fs.insert(ao, helper);

    // Inject pre-fog right before inject_fog's fog application line so distance fog always covers tinted cars.
    const char* fog_marker = "if (uFogN.w > 3.5) d.xyz *= vFog;";
    int patched = 0;
    for (size_t pos = fs.find(fog_marker); pos != std::string::npos; pos = fs.find(fog_marker, pos + 1)) {
        const std::string rep = std::string("if (rkVeh.x > 0.5) { d.xyz = rk_veh_tint(d.xyz); d = rk_veh_glass(d); } ") + fog_marker;
        fs.replace(pos, std::strlen(fog_marker), rep);
        pos += rep.size();
        ++patched;
    }
    // Fallback if shader had no matching fog line (should not happen after inject_fog succeeds)
    if (patched == 0) {
        const size_t b = fs.find("void main(");
        if (b != std::string::npos) {
            fs.replace(b, std::strlen("void main("), "void rkVehBase(");
            fs += "\nvoid main() { rkVehBase(); if (rkVeh.x > 0.5) { fragColor.rgb = rk_veh_tint(fragColor.rgb); fragColor = rk_veh_glass(fragColor); } }\n";
        }
    }
}

inline bool draw_qualified_vehicle(const Uniforms& u, GLenum mode, GLsizei count, GLenum type, const void* idx, bool blended, bool premul = true) {
    // 1 ns lock-free fast exit on stock levels, non-vehicle draws, or disabled vehicles (zero mutex/copy).
    if (!::trmod::veh_rt::active_in_level()) return false;
    const auto& ad = ::trmod::veh_rt::active_draw();
    if (!ad.active || u.mask < 0 || mode != GL_TRIANGLES) return false;
    const auto& item = ad.item;
    if (!item.unique_anchor) return false;

    // Restrict uVehTint/uVehRoofTint strictly to solid Shader 14 paint pass (record 2)
    // and uVehRimTint strictly to solid Shader 3 metal pass (record 1), leaving glass,
    // seats, interior, and spare wheel completely untinted.
    const uint32_t idx_stride = (type == 0x1405u /*GL_UNSIGNED_INT*/) ? 4u : 2u;
    const uint32_t first_idx  = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(idx) / idx_stride);
    const uint32_t ucount     = (count > 0) ? static_cast<uint32_t>(count) : 0u;
    const bool is_paint_pass  = !blended && (!item.has_shader_ranges ||
                                             (item.paint_idx_count > 0u &&
                                              first_idx == item.paint_idx_start &&
                                              ucount == item.paint_idx_count));
    const bool is_rim_pass    = !blended && (!item.has_shader_ranges ||
                                             (item.rim_idx_count > 0u &&
                                              first_idx == item.rim_idx_start &&
                                              ucount == item.rim_idx_count));

    const float mask_v[4] = {
        static_cast<float>(item.body_bone_mask & 0xFFFFu),
        static_cast<float>((item.body_bone_mask >> 16) & 0xFFFFu),
        static_cast<float>(item.dent_count),
        1.0f
    };
    const float anc_v[4]  = {item.anchor_x, item.anchor_y, item.anchor_z, 320.0f};
    const float tint_v[4] = {item.paint[0], item.paint[1], item.paint[2],
                             (is_paint_pass && item.use_paint_tint) ? 1.0f : 0.0f};
    const float roof_v[4] = {item.roof_paint[0], item.roof_paint[1], item.roof_paint[2],
                             (is_paint_pass && item.has_roof_tint) ? 1.0f : 0.0f};
    const float rim_v[4]  = {item.rim_paint[0], item.rim_paint[1], item.rim_paint[2],
                             (is_rim_pass && item.has_rim_tint) ? 1.0f : 0.0f};
    const float glass_scale = blended ? ::trmod::veh_rt::vehicle_glass_alpha_scale(item.object_id, item.is_wreck) : 0.0f;
    const float sch_v[4]  = {blended ? 0.0f : item.scorch, item.fire_intensity, glass_scale, premul ? 1.0f : 0.0f};
    const float dmsk_v[4] = {static_cast<float>(item.open_door_mask & 0xFFFFFu), 0.0f, 0.0f, 0.0f};
    const float zero4[4]  = {0.0f, 0.0f, 0.0f, 0.0f};

    g.Uniform4fv(u.mask, 1, mask_v);
    if (u.anchor >= 0)    g.Uniform4fv(u.anchor, 1, anc_v);
    if (u.tint >= 0)      g.Uniform4fv(u.tint, 1, tint_v);
    if (u.roof >= 0)      g.Uniform4fv(u.roof, 1, roof_v);
    if (u.rim >= 0)       g.Uniform4fv(u.rim, 1, rim_v);
    if (u.scorch >= 0)    g.Uniform4fv(u.scorch, 1, sch_v);
    if (u.door_mask >= 0) g.Uniform4fv(u.door_mask, 1, dmsk_v);
    if (u.trim >= 0)      g.Uniform4fv(u.trim, 1, (item.open_door_mask != 0u) ? item.door_trim : zero4);
    if (u.dent >= 0 && item.dent_count > 0) g.Uniform4fv(u.dent, 6, &item.dents[0][0]);

    g.DrawElements(mode, count, type, idx);

    // Mandatory immediate neutral reset after EVERY draw
    g.Uniform4fv(u.mask, 1, zero4);
    if (u.tint >= 0)      g.Uniform4fv(u.tint, 1, zero4);
    if (u.roof >= 0)      g.Uniform4fv(u.roof, 1, zero4);
    if (u.rim >= 0)       g.Uniform4fv(u.rim, 1, zero4);
    if (u.scorch >= 0)    g.Uniform4fv(u.scorch, 1, zero4);
    if (u.door_mask >= 0) g.Uniform4fv(u.door_mask, 1, zero4);
    if (u.trim >= 0)      g.Uniform4fv(u.trim, 1, zero4);
    return true;
}

} // namespace veh_gl
#else
namespace veh_gl {
// ---------------------------------------------------------------------------
// Single-batch pre-bloom VehicleFxPass (particles, skid decals, petrol nodes)
// ---------------------------------------------------------------------------
struct FxVert {
    float x, y, z;
    float u, v;
    float r, g, b, a;
    float kind; // 0 smoke/steam, 1 flame/fireball, 2 spark, 3 skid, 4 petrol
};

struct FxPass {
    GLuint prog = 0, vao = 0, vbo = 0;
    GLuint tex_smoke = 0, tex_flame = 0, tex_scorch = 0;
    GLint  u_proj = -1, u_view = -1, u_has_tex = -1;
    GLint  u_smoke = -1, u_flame = -1, u_scorch = -1;
    bool   tried = false;
    unsigned long long done_frame = 0;
    std::vector<FxVert> verts;

    GLuint load_vfx_dds(const wchar_t* name) {
        if (!g.GenTextures || !g.BindTexture || !g.TexImage2D || !g.TexParameteri) return 0;
        const wchar_t* dirs[2] = {L"VFX", L"trr_materials"};
        std::vector<uint32_t> rgba;
        int w = 0, h = 0;
        bool ok = false;
        for (const wchar_t* sub : dirs) {
            wchar_t path[MAX_PATH];
            swprintf_s(path, L"%ls\\%ls\\%ls", module_dir(), sub, name);
            if (dds_bc7_file(path, 0, &rgba, &w, &h) && w > 0 && h > 0) { ok = true; break; }
        }
        if (!ok) return 0;
        GLuint tid = 0;
        g.GenTextures(1, &tid);
        if (!tid) return 0;
        GLint prev_tex = 0;
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &prev_tex);
        g.BindTexture(GL_TEXTURE_2D, tid);
        g.TexParameteri(GL_TEXTURE_2D, 0x2801 /*GL_TEXTURE_MIN_FILTER*/, 0x2601 /*GL_LINEAR*/);
        g.TexParameteri(GL_TEXTURE_2D, 0x2800 /*GL_TEXTURE_MAG_FILTER*/, 0x2601 /*GL_LINEAR*/);
        g.TexParameteri(GL_TEXTURE_2D, 0x2802 /*GL_TEXTURE_WRAP_S*/, 0x812F /*GL_CLAMP_TO_EDGE*/);
        g.TexParameteri(GL_TEXTURE_2D, 0x2803 /*GL_TEXTURE_WRAP_T*/, 0x812F /*GL_CLAMP_TO_EDGE*/);
        g.TexImage2D(GL_TEXTURE_2D, 0, 0x8058 /*GL_RGBA8*/, w, h, 0, 0x1908 /*GL_RGBA*/, 0x1401 /*GL_UNSIGNED_BYTE*/,
                     rgba.data());
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_tex));
        return tid;
    }

    bool init() {
        if (prog) return true;
        if (tried) return false;
        tried = true;
        if (!g.GenVertexArrays || !g.BindVertexArray || !g.GenBuffers || !g.BufferData ||
            !g.EnableVertexAttribArray || !g.VertexAttribPointer || !g.DrawArraysInstanced) return false;
        const std::string vs = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec2 aUv;
layout(location=2) in vec4 aCol;
layout(location=3) in float aKind;
uniform mat4 uProj;
uniform vec4 uView[4];
out vec2 vUv;
out vec4 vCol;
out float vKind;
void main() {
    vec3 rel = aPos - vec3(uView[0].w, uView[1].w, uView[2].w);
    vec3 vp = vec3(dot(uView[0].xyz, rel), dot(uView[1].xyz, rel), dot(uView[2].xyz, rel));
    gl_Position = uProj * vec4(vp, 1.0);
    vUv = aUv;
    vCol = aCol;
    vKind = aKind;
}
)GLSL";
        const std::string fs = R"GLSL(
#version 330 core
in vec2 vUv;
in vec4 vCol;
in float vKind;
uniform vec4 uHasTex;
uniform sampler2D uTexSmoke;
uniform sampler2D uTexFlame;
uniform sampler2D uTexScorch;
out vec4 fragColor;
void main() {
    vec2 p = vUv * 2.0 - 1.0;
    float r2 = dot(p, p);
    if (vKind < 0.5) {
        if (uHasTex.x > 0.5) {
            vec4 s = texture(uTexSmoke, vUv);
            if (s.a < 0.02) discard;
            fragColor = vec4(vCol.rgb * (0.45 + 0.55 * s.rgb), vCol.a * s.a);
            return;
        }
        if (r2 > 1.0) discard;
        float soft = exp(-r2 * 2.6) * (1.0 - r2);
        fragColor = vec4(vCol.rgb, vCol.a * soft);
    } else if (vKind < 1.5) {
        if (uHasTex.y > 0.5) {
            vec4 f = texture(uTexFlame, vUv);
            if (f.a < 0.02) discard;
            fragColor = vec4(vCol.rgb * f.rgb * 1.45, vCol.a * f.a);
            return;
        }
        if (r2 > 1.0) discard;
        float soft = exp(-r2 * 2.6) * (1.0 - r2);
        vec3 col = mix(vCol.rgb, vec3(1.45, 1.12, 0.55), exp(-r2 * 4.5));
        fragColor = vec4(col, vCol.a * soft);
    } else if (vKind < 2.5) {
        if (r2 > 1.0) discard;
        float soft = exp(-r2 * 5.5) * (1.0 - r2);
        fragColor = vec4(vCol.rgb, vCol.a * soft);
    } else if (vKind < 3.5) {
        float edge = 1.0 - smoothstep(0.65, 1.0, abs(p.x));
        fragColor = vec4(vCol.rgb, vCol.a * edge);
    } else {
        if (uHasTex.z > 0.5) {
            vec4 sc = texture(uTexScorch, vUv);
            if (sc.a < 0.02) discard;
            fragColor = vec4(vCol.rgb * (0.5 + 0.5 * sc.rgb), vCol.a * sc.a);
            return;
        }
        if (r2 > 1.0) discard;
        float pool = (1.0 - smoothstep(0.45, 1.0, sqrt(r2)));
        fragColor = vec4(vCol.rgb, vCol.a * pool);
    }
}
)GLSL";
        GLuint sv = compile(GL_VERTEX_SHADER, vs, "veh fx vs", 0);
        GLuint sf = sv ? compile(GL_FRAGMENT_SHADER, fs, "veh fx fs", 0) : 0;
        if (!sf) { if (sv) g.DeleteShader(sv); return false; }
        prog = g.CreateProgram();
        g.AttachShader(prog, sv);
        g.AttachShader(prog, sf);
        g.LinkProgram(prog);
        g.DeleteShader(sv);
        g.DeleteShader(sf);
        GLint ok = 0;
        g.GetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok) { g.DeleteProgram(prog); prog = 0; return false; }
        u_proj    = g.GetUniformLocation(prog, "uProj");
        u_view    = g.GetUniformLocation(prog, "uView[0]");
        u_has_tex = g.GetUniformLocation(prog, "uHasTex");
        u_smoke   = g.GetUniformLocation(prog, "uTexSmoke");
        u_flame   = g.GetUniformLocation(prog, "uTexFlame");
        u_scorch  = g.GetUniformLocation(prog, "uTexScorch");
        tex_smoke  = load_vfx_dds(L"fx_smoke.dds");
        tex_flame  = load_vfx_dds(L"fx_flame.dds");
        tex_scorch = load_vfx_dds(L"fx_scorch.dds");
        g.GenVertexArrays(1, &vao);
        g.GenBuffers(1, &vbo);
        return true;
    }

    void push_quad(const FxVert& a, const FxVert& b, const FxVert& c, const FxVert& d) {
        verts.push_back(a); verts.push_back(b); verts.push_back(c);
        verts.push_back(a); verts.push_back(c); verts.push_back(d);
    }

    void draw(unsigned long long frame) {
        if (!::trmod::veh_rt::active_in_level() || done_frame == frame || g_level.number != 0 || g_cam_frame != frame)
            return;
        if (::trmod::veh_rt::fx_packet_seq() == 0ull) return;
        const auto pkt = ::trmod::veh_rt::snapshot_fx_packet();
        if (pkt.billboard_count <= 0 && pkt.skid_count <= 0 && pkt.petrol_count <= 0) return;
        done_frame = frame;
        if (!init()) return;

        verts.clear();
        verts.reserve(static_cast<size_t>(pkt.skid_count + pkt.petrol_count + pkt.billboard_count) * 6u);

        // 1. Skid mark quads
        for (int i = 0; i < pkt.skid_count; ++i) {
            const auto& s = pkt.skids[i];
            const float ox = s.nx * s.half_width, oz = s.nz * s.half_width;
            const float col = (s.surface == 2) ? 0.22f : 0.05f;
            push_quad({s.x0 - ox, s.y0, s.z0 - oz, 0, 0, col, col, col, s.alpha, 3.0f},
                      {s.x0 + ox, s.y0, s.z0 + oz, 1, 0, col, col, col, s.alpha, 3.0f},
                      {s.x1 + ox, s.y1, s.z1 + oz, 1, 1, col, col, col, s.alpha, 3.0f},
                      {s.x1 - ox, s.y1, s.z1 - oz, 0, 1, col, col, col, s.alpha, 3.0f});
        }

        // 2. Petrol slick nodes
        for (int i = 0; i < pkt.petrol_count; ++i) {
            const auto& p = pkt.petrol[i];
            const float r = p.radius;
            const float cr = p.burning ? 1.25f : 0.04f;
            const float cg = p.burning ? 0.48f : 0.04f;
            const float cb = p.burning ? 0.08f : 0.06f;
            push_quad({p.x - r, p.y, p.z - r, 0, 0, cr, cg, cb, p.alpha, 4.0f},
                      {p.x + r, p.y, p.z - r, 1, 0, cr, cg, cb, p.alpha, 4.0f},
                      {p.x + r, p.y, p.z + r, 1, 1, cr, cg, cb, p.alpha, 4.0f},
                      {p.x - r, p.y, p.z + r, 0, 1, cr, cg, cb, p.alpha, 4.0f});
        }

        // 3. Camera-facing billboards (smoke, steam, flame, fireball, sparks, spray, dust)
        const float rx = g_fx.view[0], ry = g_fx.view[1], rz = g_fx.view[2];
        const float ux = g_fx.view[4], uy = g_fx.view[5], uz = g_fx.view[6];
        for (int i = 0; i < pkt.billboard_count; ++i) {
            const auto& b = pkt.billboards[i];
            const float hs = b.size * 0.5f;
            const float cs = std::cos(b.rot), sn = std::sin(b.rot);
            const float ax = (rx * cs - ux * sn) * hs, ay = (ry * cs - uy * sn) * hs, az = (rz * cs - uz * sn) * hs;
            const float bx = (rx * sn + ux * cs) * hs, by = (ry * sn + uy * cs) * hs, bz = (rz * sn + uz * cs) * hs;
            const float fk = (b.kind == ::trmod::veh_rt::FxSpriteKind::Flame ||
                              b.kind == ::trmod::veh_rt::FxSpriteKind::Fireball)
                                 ? 1.0f
                                 : (b.kind == ::trmod::veh_rt::FxSpriteKind::Spark ? 2.0f : 0.0f);
            push_quad({b.x - ax - bx, b.y - ay - by, b.z - az - bz, 0, 0, b.r, b.g, b.b, b.a, fk},
                      {b.x + ax - bx, b.y + ay - by, b.z + az - bz, 1, 0, b.r, b.g, b.b, b.a, fk},
                      {b.x + ax + bx, b.y + ay + by, b.z + az + bz, 1, 1, b.r, b.g, b.b, b.a, fk},
                      {b.x - ax + bx, b.y - ay + by, b.z - az + bz, 0, 1, b.r, b.g, b.b, b.a, fk});
        }
        if (verts.empty()) return;

        // Save and restore GL state cleanly (including GL_DEPTH_TEST and active texture units)
        GLint prev_prog = 0, prev_vao = 0, prev_vbo = 0, prev_act_tex = 0;
        GLint prev_t0 = 0, prev_t1 = 0, prev_t2 = 0;
        g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prev_prog);
        g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &prev_vao);
        g.GetIntegerv(0x8894 /*GL_ARRAY_BUFFER_BINDING*/, &prev_vbo);
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &prev_act_tex);
        const GLboolean was_depth_test = g.IsEnabled(0x0B71 /*GL_DEPTH_TEST*/);
        const GlState& t = st();
        const bool was_blend = t.blend, was_cull = t.cull, was_dw = t.depth_write;
        const GLenum was_src = t.src, was_dst = t.dst;

        if (!was_depth_test) g.Enable(0x0B71 /*GL_DEPTH_TEST*/);

        g.BindVertexArray(vao);
        g.BindBuffer(0x8892 /*GL_ARRAY_BUFFER*/, vbo);
        g.BufferData(0x8892, static_cast<ptrdiff_t>(verts.size() * sizeof(FxVert)), verts.data(), 0x88E0 /*GL_STREAM_DRAW*/);
        const GLsizei stride = static_cast<GLsizei>(sizeof(FxVert));
        g.EnableVertexAttribArray(0); g.VertexAttribPointer(0, 3, GL_FLOAT, 0, stride, reinterpret_cast<const void*>(0));
        g.EnableVertexAttribArray(1); g.VertexAttribPointer(1, 2, GL_FLOAT, 0, stride, reinterpret_cast<const void*>(12));
        g.EnableVertexAttribArray(2); g.VertexAttribPointer(2, 4, GL_FLOAT, 0, stride, reinterpret_cast<const void*>(20));
        g.EnableVertexAttribArray(3); g.VertexAttribPointer(3, 1, GL_FLOAT, 0, stride, reinterpret_cast<const void*>(36));

        g.UseProgram(prog);
        g.ProgramUniformMatrix4fv(prog, u_proj, 1, 0, g_cam_proj);
        g.ProgramUniform4fv(prog, u_view, 4, g_fx.view);
        const float has_tex[4] = {tex_smoke ? 1.0f : 0.0f, tex_flame ? 1.0f : 0.0f, tex_scorch ? 1.0f : 0.0f, 0.0f};
        if (u_has_tex >= 0) g.ProgramUniform4fv(prog, u_has_tex, 1, has_tex);
        if (tex_smoke || tex_flame || tex_scorch) {
            const int u0 = 7, u1 = 8, u2 = 9;
            g.ActiveTexture(GL_TEXTURE0 + u0); g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &prev_t0); g.BindTexture(GL_TEXTURE_2D, tex_smoke);
            g.ActiveTexture(GL_TEXTURE0 + u1); g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &prev_t1); g.BindTexture(GL_TEXTURE_2D, tex_flame);
            g.ActiveTexture(GL_TEXTURE0 + u2); g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &prev_t2); g.BindTexture(GL_TEXTURE_2D, tex_scorch);
            if (u_smoke >= 0)  g.ProgramUniform1iv(prog, u_smoke, 1, &u0);
            if (u_flame >= 0)  g.ProgramUniform1iv(prog, u_flame, 1, &u1);
            if (u_scorch >= 0) g.ProgramUniform1iv(prog, u_scorch, 1, &u2);
        }

        st_enable(GL_BLEND, true);
        st_blend_func(0x0302 /*GL_SRC_ALPHA*/, 0x0303 /*GL_ONE_MINUS_SRC_ALPHA*/);
        st_enable(GL_CULL_FACE, false);
        st_depth_mask(false);

        g.DrawArraysInstanced(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()), 1);

        st_depth_mask(was_dw);
        st_enable(GL_CULL_FACE, was_cull);
        st_blend_func(was_src, was_dst);
        st_enable(GL_BLEND, was_blend);
        if (!was_depth_test) g.Disable(0x0B71 /*GL_DEPTH_TEST*/);
        if (tex_smoke || tex_flame || tex_scorch) {
            g.ActiveTexture(GL_TEXTURE0 + 7); g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_t0));
            g.ActiveTexture(GL_TEXTURE0 + 8); g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_t1));
            g.ActiveTexture(GL_TEXTURE0 + 9); g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_t2));
        }
        g.ActiveTexture(static_cast<GLenum>(prev_act_tex));
        g.BindBuffer(0x8892, static_cast<GLuint>(prev_vbo));
        g.BindVertexArray(static_cast<GLuint>(prev_vao));
        g.UseProgram(static_cast<GLuint>(prev_prog));
    }
};

inline FxPass& fx_pass() {
    static FxPass p;
    return p;
}

} // namespace veh_gl
#endif
