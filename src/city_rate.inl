// Paint where the eye looks (inside city_gl.cpp's own namespace). A picture of 2160 lines has four times the points of one of 1080, and most
// of them say what their neighbour says: a wall in shadow, the sky's side of a roof, all of a wet night. The last picture is looked over in
// squares of the card's (16 x 16 points): how much does the light change over two points, against how bright it is there. Where nobody could
// tell, two or four points are painted at once (NV_shading_rate_image). What stands where, and every edge, is still every point's own.
// The squares are found again by the turn of the head alone; what comes into the picture is painted in full the first time.
const char* const tally_cs = R"GLSL(#version 450 core
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 100) uniform sampler2D tPicture;
layout(rg8, binding = 0) writeonly uniform image2D oTally;
layout(location = 0) uniform vec4 uAt;       // the picture's corner and size
layout(location = 1) uniform vec4 uHow;      // points to a square; 1: the numbers are light, not what the monitor gets
float seen(ivec2 p) {
    float l = dot(texelFetch(tPicture, ivec2(uAt.xy) + clamp(p, ivec2(0), ivec2(uAt.zw) - 1), 0).rgb, vec3(.25, .62, .13));
    return uHow.y > .5 ? sqrt(max(l, 0.) / (1. + max(l, 0.) * .4)) : l;
}
void main() {
    ivec2 at = ivec2(gl_GlobalInvocationID.xy), side = ivec2(uHow.x);
    vec2 sum = vec2(0.), most = vec2(0.);
    float mean = 0.;
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) {
        ivec2 p = at * side + ivec2(x * 2 + (y & 1), y * 2 + (x & 1)) * side / 16;
        float a = seen(p);
        vec2 d = abs(vec2(seen(p + ivec2(2, 0)), seen(p + ivec2(0, 2))) - a);
        sum += d * d; most = max(most, d); mean += a;
    }
    // Small letters in a plain field: few points, but strong ones. In the dark the eye does not go by shares any more.
    vec2 e = max(sqrt(sum / 64.), most * .3) / max(mean / 64. + .07, .2);
    imageStore(oTally, at, vec4(clamp(e * 2., 0., 1.), 0., 0.));
}
)GLSL";
const char* const rate_cs = R"GLSL(#version 450 core
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 101) uniform sampler2D tTally;
layout(r8ui, binding = 1) writeonly uniform uimage2D oRate;
layout(location = 0) uniform vec4 uTurn[3];  // from this picture's place to the last one's
layout(location = 3) uniform vec4 uSize;     // points to a square, how much may go unseen, the picture's size
void main() {
    ivec2 at = ivec2(gl_GlobalInvocationID.xy), n = textureSize(tTally, 0);
    vec3 ray = vec3((vec2(at) + .5) * uSize.x / uSize.zw * 2. - 1., 1.);
    vec3 q = vec3(dot(uTurn[0].xyz, ray), dot(uTurn[1].xyz, ray), dot(uTurn[2].xyz, ray));
    vec2 was = (q.xy / max(q.z, 1e-4) * .5 + .5) * uSize.zw / uSize.x - .5;
    uint rate = 0u;
    if (q.z > 0. && all(greaterThan(was, vec2(-.6))) && all(lessThan(was, vec2(n) - .4))) {
        ivec2 a = ivec2(floor(was));
        vec2 f = was - vec2(a), e = vec2(0.);
        for (int k = 0; k < 4; ++k) {
            ivec2 o = ivec2(k & 1, k >> 1);
            vec2 w = mix(1. - f, f, vec2(o));
            if (w.x * w.y > .05) e = max(e, texelFetch(tTally, clamp(a + o, ivec2(0), n - 1), 0).xy);
        }
        bvec2 far = lessThan(e, vec2(uSize.y * 2.));
        rate = far.x && far.y ? (max(e.x, e.y) < uSize.y * .5 ? 4u : 3u) : far.x ? 1u : far.y ? 2u : 0u;
    }
    imageStore(oRate, at, uvec4(rate));
}
)GLSL";

struct Coarse {
    GLuint p_tally = 0, p_rate = 0, tally = 0, rate = 0, copy = 0, copy_fb = 0;
    GLint side = 0, w = 0, h = 0, of = -1;
    bool never = false, there = false, light = false, told = false;
    float rows[3][4] = {}, proj[16] = {};
} coarse;

void coarse_drop() {
    const GLuint t[] = {coarse.tally, coarse.rate, coarse.copy};
    gl.DeleteTextures(3, t);
    gl.DeleteFramebuffers(1, &coarse.copy_fb);
    coarse.tally = coarse.rate = coarse.copy = coarse.copy_fb = 0;
    coarse.w = coarse.h = 0; coarse.of = -1; coarse.there = false;
}
// How much a square may lose, by the governor's step: on a fine picture a little from the beginning.
float unseen(const View& v) {
    static const float much[5] = {.022f, .034f, .052f, .08f, .12f};
    const float fine = (std::min)(1.f, (std::max)(0.f, float(v.height) / 1080.f - 1.f));      // points half as large: twice as much
    const int step = (std::max)(0, (std::min)(4, v.give));
    return step ? much[step] * (.5f + .5f * fine) : much[0] * fine;
}
// Before the paint: this picture's squares. False: this card cannot, or nothing is known yet.
bool coarse_plan(const View& v, const GLint* view, GLint fb) {
    if (coarse.never || !coarse.there || !coarse.p_rate || coarse.of != fb || coarse.w != view[2] || coarse.h != view[3] || (card::trial & 512)) return false;
    const float much = unseen(v);
    if (much <= 0 || !v.proj[11] || !v.proj[0] || !v.proj[5]) return false;
    // clip -> eye -> world -> the last picture's eye -> its clip; far things only turn, and near ones are much like their neighbours
    float ray[3][3], m[3][3], turn[3][4] = {};
    const float* p = v.proj, z = 1.f / p[11];
    const float back[3][3] = {{1.f / p[0], 0, -p[8] * z / p[0]}, {0, 1.f / p[5], -p[9] * z / p[5]}, {0, 0, z}};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
        ray[i][j] = 0;
        for (int k = 0; k < 3; ++k) ray[i][j] += v.rows[k * 4 + i] * back[k][j];
    }
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
        m[i][j] = 0;
        for (int k = 0; k < 3; ++k) m[i][j] += coarse.rows[i][k] * ray[k][j];
    }
    const float* o = coarse.proj;
    for (int j = 0; j < 3; ++j) {
        turn[0][j] = o[0] * m[0][j] + o[8] * m[2][j];
        turn[1][j] = o[5] * m[1][j] + o[9] * m[2][j];
        turn[2][j] = o[11] * m[2][j];
    }
    const float size[4] = {float(coarse.side), much, float(coarse.w), float(coarse.h)};
    gl.ProgramUniform4fv(coarse.p_rate, 0, 3, turn[0]);
    gl.ProgramUniform4fv(coarse.p_rate, 3, 1, size);
    gl.UseProgram(coarse.p_rate);
    gl.BindTextureUnit(101, coarse.tally); gl.BindSampler(101, 0);
    gl.BindImageTexture(1, coarse.rate, 0, 0, 0, 0x88B9, 0x8232);
    gl.DispatchCompute(GLuint((coarse.w + coarse.side - 1) / coarse.side + 7) / 8, GLuint((coarse.h + coarse.side - 1) / coarse.side + 7) / 8, 1);
    gl.MemoryBarrier(0x20 | 0x8 | 0x400);
    // two beside each other, two over each other, four; the last step paints two at once whatever is there, and sixteen where there is nothing
    const GLenum how[5] = {v.give >= 4 ? 0x9567u : 0x9565u, 0x9567u, v.give >= 4 ? 0x9568u : 0x9566u, 0x9568u, v.give >= 4 ? 0x956Bu : 0x9568u};
    gl.BindShadingRateImageNV(coarse.rate);
    gl.ShadingRateImagePaletteNV(0, 0, 5, how);
    return true;
}
// After it: what the next one may leave out. The picture itself where it is a texture, else a copy.
void coarse_tally(const View& v, const GLint* view, GLint fb) {
    coarse.there = false;
    if (coarse.never || !coarse.side || !coarse.p_tally || !coarse.p_rate || v.height < 16 || unseen(v) <= 0 || (card::trial & 512)) return;
    const int w = view[2], h = view[3], tw = (w + coarse.side - 1) / coarse.side, th = (h + coarse.side - 1) / coarse.side;
    if (w < 64 || h < 64) return;
    const GLenum at = fb ? 0x8CE0 : 0x0402;
    GLint kind = 0, name = 0, type = 0, encoding = 0;
    gl.GetNamedFramebufferAttachmentParameteriv(GLuint(fb), at, 0x8CD0, &kind);
    if (kind == 0x1702) gl.GetNamedFramebufferAttachmentParameteriv(GLuint(fb), at, 0x8CD1, &name);
    if (coarse.w != w || coarse.h != h || coarse.of != fb) {
        coarse_drop();
        gl.GetNamedFramebufferAttachmentParameteriv(GLuint(fb), at, 0x8211, &type);
        gl.GetNamedFramebufferAttachmentParameteriv(GLuint(fb), at, 0x8210, &encoding);
        for (int e = 0; e < 16 && gl.GetError(); ++e) {}
        coarse.light = type == 0x1406 || (name && encoding == 0x8C40);
        gl.CreateTextures(TEX2D, 1, &coarse.tally); gl.TextureStorage2D(coarse.tally, 1, 0x822B, tw, th);
        gl.CreateTextures(TEX2D, 1, &coarse.rate); gl.TextureStorage2D(coarse.rate, 1, 0x8232, tw, th);
        for (GLuint t : {coarse.tally, coarse.rate}) { gl.TextureParameteri(t, 0x2801, 0x2600); gl.TextureParameteri(t, 0x2800, 0x2600); }
        coarse.w = w; coarse.h = h; coarse.of = fb;
        if (gl.GetError()) { coarse_drop(); coarse.never = true; log("city: the squares of the picture cannot be kept on this card"); return; }
        if (!coarse.told) log("city: paint by what the eye can tell, squares of %d points, %d x %d of them; the picture is %s%s", coarse.side, tw, th,
                              name ? "a texture" : "copied", coarse.light ? ", in light" : "");
        coarse.told = true;
    }
    GLuint from = GLuint(name);
    if (!from) {
        if (!coarse.copy) {
            gl.CreateTextures(TEX2D, 1, &coarse.copy); gl.TextureStorage2D(coarse.copy, 1, coarse.light ? 0x881A : 0x8058, w, h);
            gl.TextureParameteri(coarse.copy, 0x2801, 0x2600); gl.TextureParameteri(coarse.copy, 0x2800, 0x2600);
            gl.CreateFramebuffers(1, &coarse.copy_fb);
            gl.NamedFramebufferTexture(coarse.copy_fb, 0x8CE0, coarse.copy, 0);
        }
        const GLboolean cut = gl.IsEnabled(SCISSOR);
        if (cut) gl.Disable(SCISSOR);
        gl.BlitNamedFramebuffer(GLuint(fb), coarse.copy_fb, view[0], view[1], view[0] + w, view[1] + h, 0, 0, w, h, 0x4000, 0x2600);
        if (cut) gl.Enable(SCISSOR);
        from = coarse.copy;
    }
    const float where[4] = {name ? float(view[0]) : 0.f, name ? float(view[1]) : 0.f, float(w), float(h)}, how[4] = {float(coarse.side), coarse.light ? 1.f : 0.f};
    gl.ProgramUniform4fv(coarse.p_tally, 0, 1, where);
    gl.ProgramUniform4fv(coarse.p_tally, 1, 1, how);
    gl.UseProgram(coarse.p_tally);
    gl.BindTextureUnit(100, from); gl.BindSampler(100, 0);
    gl.BindImageTexture(0, coarse.tally, 0, 0, 0, 0x88B9, 0x822B);
    gl.MemoryBarrier(0x400 | 0x8);
    gl.DispatchCompute(GLuint(tw + 7) / 8, GLuint(th + 7) / 8, 1);
    gl.MemoryBarrier(0x20 | 0x8);
    gl.BindTextureUnit(100, 0);
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) coarse.rows[i][k] = v.rows[i * 4 + k];
    memcpy(coarse.proj, v.proj, sizeof coarse.proj);
    coarse.there = true;
}
