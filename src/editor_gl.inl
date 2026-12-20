// Included by rock.cpp, before hk_swap_buffers: the editor's drawing (editor.h / editor.cpp). The world pass runs from
// eyes_pass, in the scene's framebuffer with its depth and the main camera's matrices (like the Home props); the
// panel, the pointer and the dragged rectangle from SwapBuffers, over the finished picture (like the loading card).
inline int ed_min(int a, int b) { return a < b ? a : b; }
inline int ed_max(int a, int b) { return a > b ? a : b; }
inline int ed_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

struct EditorGl {
    bool tried = false;
    GLuint prog = 0, vao = 0, vbo = 0, vao_hl = 0, vbo_hl = 0;
    GLint u_view = -1, u_proj = -1, u_tint = -1;
    EdFrame fr;
    unsigned have = ~0u;
    GLsizei n_tris = 0, n_lines = 0;
    unsigned long long done = kNever;
    GLuint tex_panel = 0, tex_ptr = 0, tex_dot = 0;
    int pw = 0, ph = 0, font_px = 0;
    unsigned panel_ver = ~0u;
    std::wstring text;
};
EditorGl g_ed;

bool ed_init() {
    EditorGl& e = g_ed;
    if (e.tried) return e.prog != 0;
    e.tried = true;
    if (!g.GenVertexArrays || !g.BindVertexArray || !g.DrawArraysInstanced || !g.GenBuffers || !g.BindBuffer ||
        !g.BufferData || !g.VertexAttribPointer || !g.EnableVertexAttribArray)
        return false;
    const char* vs = R"GLSL(#version 400 core
uniform vec4 uViewMatrix[4];
uniform mat4 uProjMatrix;
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aCol;
out vec4 vCol;
void main(){
    vec3 p=aPos-vec3(uViewMatrix[0].w,uViewMatrix[1].w,uViewMatrix[2].w);
    gl_Position=uProjMatrix*vec4(dot(uViewMatrix[0].xyz,p),dot(uViewMatrix[1].xyz,p),dot(uViewMatrix[2].xyz,p),1.);
    vCol=aCol;
}
)GLSL";
    const char* fs = R"GLSL(#version 400 core
uniform vec4 uTint;
in vec4 vCol;
out vec4 frag;
void main(){
    float a=vCol.a*uTint.a;
    frag=vec4(vCol.rgb*uTint.rgb*a,a);
}
)GLSL";
    GLuint v = compile(GL_VERTEX_SHADER, vs, "editor vertex", 0);
    GLuint f = v ? compile(GL_FRAGMENT_SHADER, fs, "editor fragment", 0) : 0;
    if (!f) {
        if (v) g.DeleteShader(v);
        return false;
    }
    GLuint q = g.CreateProgram();
    g.AttachShader(q, v);
    g.AttachShader(q, f);
    g.LinkProgram(q);
    GLint ok = 0;
    g.GetProgramiv(q, GL_LINK_STATUS, &ok);
    g.DetachShader(q, v);
    g.DeleteShader(v);
    g.DetachShader(q, f);
    g.DeleteShader(f);
    e.u_view = g.GetUniformLocation(q, "uViewMatrix");
    e.u_proj = g.GetUniformLocation(q, "uProjMatrix");
    e.u_tint = g.GetUniformLocation(q, "uTint");
    if (!ok || e.u_view < 0 || e.u_proj < 0 || e.u_tint < 0) {
        g.DeleteProgram(q);
        log("editor: the overlay's program does not link");
        return false;
    }
    GLint old_vao = 0, old_buf = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &old_vao);
    g.GetIntegerv(0x8894 /*GL_ARRAY_BUFFER_BINDING*/, &old_buf);
    for (int k = 0; k < 2; ++k) {
        GLuint& a = k ? e.vao_hl : e.vao;
        GLuint& b = k ? e.vbo_hl : e.vbo;
        g.GenVertexArrays(1, &a);
        g.GenBuffers(1, &b);
        g.BindVertexArray(a);
        g.BindBuffer(0x8892 /*GL_ARRAY_BUFFER*/, b);
        g.VertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(EdVtx), reinterpret_cast<void*>(uintptr_t(0)));
        g.VertexAttribPointer(1, 4, 0x1401 /*GL_UNSIGNED_BYTE*/, 1, sizeof(EdVtx), reinterpret_cast<void*>(uintptr_t(12)));
        g.EnableVertexAttribArray(0);
        g.EnableVertexAttribArray(1);
    }
    g.BindBuffer(0x8892, static_cast<GLuint>(old_buf));
    g.BindVertexArray(static_cast<GLuint>(old_vao));
    e.prog = q;
    log("editor: overlay renderer ready");
    return true;
}

void editor_world_pass() {
    EditorGl& e = g_ed;
    const auto frame = frame_id();
    if (e.done == frame || g_cam_frame != frame) return;
    e.done = frame;
    editor_set_proj(g_cam_proj[0], g_cam_proj[5]);
    if (!editor_frame(&e.fr, e.have) || !ed_init()) return;
    GLint old_vao = 0, old_prog = 0, old_buf = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &old_vao);
    g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &old_prog);
    g.GetIntegerv(0x8894, &old_buf);
    const GLboolean depth = g.IsEnabled(0x0B71 /*GL_DEPTH_TEST*/);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    if (e.fr.version != e.have) {
        std::vector<EdVtx> all;
        all.reserve(e.fr.tris.size() + e.fr.lines.size());
        all.insert(all.end(), e.fr.tris.begin(), e.fr.tris.end());
        all.insert(all.end(), e.fr.lines.begin(), e.fr.lines.end());
        g.BindBuffer(0x8892, e.vbo);
        g.BufferData(0x8892, static_cast<ptrdiff_t>(all.size() * sizeof(EdVtx)), all.empty() ? nullptr : all.data(),
                     0x88E4 /*GL_STATIC_DRAW*/);
        e.n_tris = static_cast<GLsizei>(e.fr.tris.size());
        e.n_lines = static_cast<GLsizei>(e.fr.lines.size());
        e.have = e.fr.version;
        e.fr.tris.clear();
        e.fr.lines.clear();
    }
    if (!depth) g.Enable(0x0B71);
    // The depth test as the scene was drawn: the comparison the game left may be one of a pass's own (EQUAL...), so
    // "nearer or the same" is chosen anew, the right way round for the depth the buffer was cleared to.
    GLint old_func = 0x0201;
    GLfloat clear = 1.f, range[2] = {0.f, 1.f};
    g.GetIntegerv(0x0B74 /*GL_DEPTH_FUNC*/, &old_func);
    if (g.GetFloatv) {
        g.GetFloatv(0x0B73 /*GL_DEPTH_CLEAR_VALUE*/, &clear);
        g.GetFloatv(0x0B70 /*GL_DEPTH_RANGE*/, range);
    }
    const bool reversed = old_func == 0x0204 || old_func == 0x0206 || (old_func != 0x0201 && old_func != 0x0203 && clear < .5f);
    static bool logged = false;
    if (!logged) {
        logged = true;
        log("editor: the scene's depth: function 0x%X, cleared to %.2f, range %.2f..%.2f (%s)", old_func, clear, range[0],
            range[1], reversed ? "reversed" : "near small");
    }
    if (g.DepthFunc) g.DepthFunc(reversed ? 0x0206 /*GL_GEQUAL*/ : 0x0203 /*GL_LEQUAL*/);
    st_enable(GL_BLEND, true);
    st_blend_func(GL_ONE_, 0x0303 /*GL_ONE_MINUS_SRC_ALPHA*/);
    if (cull) st_enable(GL_CULL_FACE, false);
    st_depth_mask(false);
    g.UseProgram(e.prog);
    g.ProgramUniform4fv(e.prog, e.u_view, 4, g_fx.view);
    g.ProgramUniformMatrix4fv(e.prog, e.u_proj, 1, 0, g_cam_proj);
    const float full[4] = {1, 1, 1, 1}, faint[4] = {1, 1, 1, .32f};
    if (e.fr.overlay && (e.n_tris || e.n_lines)) {
        g.BindVertexArray(e.vao);
        for (int pass = 0; pass < (e.fr.xray ? 2 : 1); ++pass) {
            if (pass == 1) g.Disable(0x0B71);
            g.ProgramUniform4fv(e.prog, e.u_tint, 1, pass ? faint : full);
            if (e.n_tris) g.DrawArraysInstanced(GL_TRIANGLES, 0, e.n_tris, 1);
            if (e.n_lines) g.DrawArraysInstanced(0x0001 /*GL_LINES*/, e.n_tris, e.n_lines, 1);
        }
    }
    if (!e.fr.ghost.empty()) {
        g.Enable(0x0B71);
        g.BindBuffer(0x8892, e.vbo_hl);
        g.BufferData(0x8892, static_cast<ptrdiff_t>(e.fr.ghost.size() * sizeof(EdVtx)), e.fr.ghost.data(), 0x88E8);
        g.BindVertexArray(e.vao_hl);
        g.ProgramUniform4fv(e.prog, e.u_tint, 1, full);
        g.DrawArraysInstanced(GL_TRIANGLES, 0, static_cast<GLsizei>(e.fr.ghost.size()), 1);
    }
    if (!e.fr.hl_lines.empty()) {   // the pointer's and the selection's outlines, through everything
        g.Disable(0x0B71);
        g.BindBuffer(0x8892, e.vbo_hl);
        g.BufferData(0x8892, static_cast<ptrdiff_t>(e.fr.hl_lines.size() * sizeof(EdVtx)), e.fr.hl_lines.data(),
                     0x88E8 /*GL_DYNAMIC_DRAW*/);
        g.BindVertexArray(e.vao_hl);
        g.ProgramUniform4fv(e.prog, e.u_tint, 1, full);
        g.DrawArraysInstanced(0x0001, 0, static_cast<GLsizei>(e.fr.hl_lines.size()), 1);
    }
    if (g.DepthFunc) g.DepthFunc(static_cast<GLenum>(old_func));
    if (depth) g.Enable(0x0B71);
    else g.Disable(0x0B71);
    g.BindBuffer(0x8892, static_cast<GLuint>(old_buf));
    g.BindVertexArray(static_cast<GLuint>(old_vao));
    g.UseProgram(static_cast<GLuint>(old_prog));
    st_depth_mask(write);
    if (cull) st_enable(GL_CULL_FACE, true);
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
}

// The panel: the editor's text, painted with GDI when it changes (straight alpha, BGRA as GDI leaves it; kPostUi
// swaps and premultiplies).
void ed_paint_panel(const std::wstring& text, int win_w, int win_h) {
    EditorGl& e = g_ed;
    std::vector<std::wstring> lines;
    std::vector<int> tags;
    for (size_t s = 0; s <= text.size();) {
        size_t n = text.find(L'\n', s);
        if (n == std::wstring::npos) n = text.size();
        std::wstring l = text.substr(s, n - s);
        int tag = 0;
        if (!l.empty() && l[0] >= 1 && l[0] <= 3) {
            tag = l[0];
            l.erase(0, 1);
        }
        lines.push_back(l);
        tags.push_back(tag);
        s = n + 1;
    }
    const int px = ed_clamp(win_h / 50, 13, 28);
    const int w = ed_min(ed_max(360, win_w - 28), px * 62);
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return;
    HFONT f_body = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic");
    HFONT f_head = CreateFontW(-(px + 1), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic");
    const HGDIOBJ of = SelectObject(dc, f_body);
    const int pad = px * 2 / 3;
    std::vector<int> hs(lines.size());
    int h = pad;
    for (size_t i = 0; i < lines.size(); ++i) {
        SelectObject(dc, tags[i] == 1 ? f_head : f_body);
        RECT r = {0, 0, w - 2 * pad, 0};
        DrawTextW(dc, lines[i].empty() ? L" " : lines[i].c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        hs[i] = ed_max(static_cast<int>(r.bottom), px);
        h += hs[i] + 2;
    }
    h += pad;
    h = ed_min(h, ed_max(64, win_h - 28));
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bm && bits) {
        const HGDIOBJ ob = SelectObject(dc, bm);
        HBRUSH bg = CreateSolidBrush(RGB(14, 17, 23));
        HBRUSH bd = CreateSolidBrush(RGB(214, 170, 64));
        RECT full = {0, 0, w, h};
        FillRect(dc, &full, bg);
        RECT bar = {0, 0, 3, h};
        FillRect(dc, &bar, bd);
        SetBkMode(dc, TRANSPARENT);
        int y = pad;
        for (size_t i = 0; i < lines.size() && y < h - pad; ++i) {
            SelectObject(dc, tags[i] == 1 ? f_head : f_body);
            SetTextColor(dc, tags[i] == 1 ? RGB(246, 206, 110) : tags[i] == 2 ? RGB(150, 162, 182)
                                                              : tags[i] == 3 ? RGB(150, 232, 170) : RGB(226, 232, 242));
            RECT r = {pad, y, w - pad, y + hs[i]};
            DrawTextW(dc, lines[i].c_str(), -1, &r, DT_WORDBREAK | DT_NOPREFIX);
            y += hs[i] + 2;
        }
        GdiFlush();
        uint8_t* p = static_cast<uint8_t*>(bits);
        for (int i = 0; i < w * h; ++i, p += 4) {
            const bool is_bg = p[0] == 23 && p[1] == 17 && p[2] == 14;
            p[3] = is_bg ? 200 : 255;
        }
        with_texture(kPostUnit, GL_TEXTURE_2D, e.tex_panel, [&] {
            g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, bits);
        });
        e.pw = w;
        e.ph = h;
        SelectObject(dc, ob);
        DeleteObject(bg);
        DeleteObject(bd);
    }
    if (bm) DeleteObject(bm);
    SelectObject(dc, of);
    DeleteObject(f_body);
    DeleteObject(f_head);
    DeleteDC(dc);
}

void ed_make_marks() {
    EditorGl& e = g_ed;
    if (e.tex_ptr) return;
    constexpr int S = 25, C = 12;
    std::vector<uint32_t> px(S * S, 0);
    auto put = [&](int x, int y, uint32_t c) {
        if (x >= 0 && y >= 0 && x < S && y < S) px[static_cast<size_t>(y * S + x)] = c;
    };
    const uint32_t dark = 0xC0000000u, white = 0xFFFFFFFFu;   // (BGRA as bytes: a in the top byte)
    for (int pass = 0; pass < 2; ++pass)
        for (int d = 3; d <= C; ++d)
            for (int o = -1; o <= 1; ++o) {
                const uint32_t c = pass ? (o == 0 ? white : 0) : dark;
                if (pass && o) continue;
                for (int s = -1; s <= 1; s += 2) {
                    put(C + s * d, C + o, c);
                    put(C + o, C + s * d, c);
                }
            }
    put(C, C, white);
    with_texture(kPostUnit, GL_TEXTURE_2D, e.tex_ptr, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    });
    const uint32_t dot = 0xFFFFD600u;   // gold (bytes B 0x00, G 0xD6, R 0xFF, A 0xFF)
    with_texture(kPostUnit, GL_TEXTURE_2D, e.tex_dot, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &dot);
    });
}

bool ed_write_shot(HDC dc, const std::wstring& path) {
    HWND w = WindowFromDC(dc);
    RECT rc = {};
    if (!w || !GetClientRect(w, &rc) || rc.right < 16 || rc.bottom < 16) return false;
    const int W = rc.right, H = rc.bottom;
    static auto ReadPixels = reinterpret_cast<void(RK_API*)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)>(
        GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glReadPixels"));
    if (!ReadPixels || !g.BindFramebuffer || !g.ReadBuffer) return false;
    GLint readfb = 0, pack = 0, rb = 0;
    g.GetIntegerv(0x8CAA, &readfb);
    g.GetIntegerv(0x88ED, &pack);
    g.GetIntegerv(0x0C02, &rb);
    if (pack) g.BindBuffer(0x88EB, 0);
    g.BindFramebuffer(0x8CA8, 0);
    g.ReadBuffer(0x0405);
    std::vector<uint8_t> px(static_cast<size_t>(W) * H * 4);
    ReadPixels(0, 0, W, H, 0x80E1 /*GL_BGRA*/, GL_UNSIGNED_BYTE, px.data());
    g.ReadBuffer(static_cast<GLenum>(rb));
    g.BindFramebuffer(0x8CA8, static_cast<GLuint>(readfb));
    if (pack) g.BindBuffer(0x88EB, static_cast<GLuint>(pack));
    const int k = (W + 1599) / 1600;   // at most 1600 across (a list of them stays small): k x k pixels averaged
    const int OW = W / k, OH = H / k;
    if (k > 1) {
        std::vector<uint8_t> q(static_cast<size_t>(OW) * OH * 4);
        for (int y = 0; y < OH; ++y)
            for (int x = 0; x < OW; ++x)
                for (int c = 0; c < 3; ++c) {
                    unsigned sum = 0;
                    for (int j = 0; j < k; ++j)
                        for (int i = 0; i < k; ++i)
                            sum += px[(static_cast<size_t>(y * k + j) * W + static_cast<size_t>(x * k + i)) * 4 + c];
                    q[(static_cast<size_t>(y) * OW + x) * 4 + c] = static_cast<uint8_t>(sum / static_cast<unsigned>(k * k));
                }
        px.swap(q);
    }
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") || !f) return false;
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    ih.biSize = sizeof ih;
    ih.biWidth = OW;
    ih.biHeight = OH;   // (bottom-up, as GL reads)
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    ih.biCompression = BI_RGB;
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + static_cast<DWORD>(px.size());
    for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
    const bool ok = fwrite(&fh, sizeof fh, 1, f) == 1 && fwrite(&ih, sizeof ih, 1, f) == 1 &&
                    fwrite(px.data(), 1, px.size(), f) == px.size();
    fclose(f);
    return ok;
}

// From SwapBuffers: the screenshot a request wants (the picture without the panel), then the panel, the pointer and
// the dragged rectangle.
void editor_hud_draw(HDC dc) {
    EditorGl& e = g_ed;
    std::wstring shot;
    if (editor_shot_wanted(&shot)) editor_shot_done(ed_write_shot(dc, shot));
    int px = 0, py = 0, dx = -1, dy = -1;
    unsigned ver = e.panel_ver;
    if (!editor_hud(&e.text, &ver, &px, &py, &dx, &dy)) return;
    if (!post_build()) return;
    RECT rc = {};
    const HWND wnd = WindowFromDC(dc);
    if (!wnd || !GetClientRect(wnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    const int W = rc.right, H = rc.bottom;
    const int want_px = ed_clamp(H / 50, 13, 28);
    if (ver != e.panel_ver || want_px != e.font_px) {
        ed_paint_panel(e.text, W, H);
        e.panel_ver = ver;
        e.font_px = want_px;
    }
    ed_make_marks();
    const Post& p = g_pp;
    GLint drawfb = 0, vao = 0, active = 0, prog = 0, vp[4] = {};
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(GL_CURRENT_PROGRAM_, &prog);
    g.GetIntegerv(GL_VIEWPORT_, vp);
    const GLboolean depth_test = g.IsEnabled(GL_DEPTH_TEST_), stencil = g.IsEnabled(GL_STENCIL_TEST_),
                    scissor = g.IsEnabled(GL_SCISSOR_TEST_), srgb = g.IsEnabled(GL_FRAMEBUFFER_SRGB_);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    if (depth_test) g.Disable(GL_DEPTH_TEST_);
    if (stencil) g.Disable(GL_STENCIL_TEST_);
    if (scissor) g.Disable(GL_SCISSOR_TEST_);
    if (srgb) g.Disable(GL_FRAMEBUFFER_SRGB_);
    if (cull) st_enable(GL_CULL_FACE, false);
    if (depth_write) st_depth_mask(false);
    if (!blend) st_enable(GL_BLEND, true);
    st_blend_func(GL_ONE_, 0x0303);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, 0);
    g.BindVertexArray(p.vao);
    g.ActiveTexture(GL_TEXTURE0 + kPostUnit);
    g.UseProgram(p.p_ui);
    const GLint u = kPostUnit;
    g.ProgramUniform1iv(p.p_ui, p.ui_tex, 1, &u);
    auto quad = [&](GLuint tex, int x, int y_top, int w, int h) {   // (y from the top, as the window counts)
        if (!tex || w <= 0 || h <= 0) return;
        g.Viewport(x, H - y_top - h, w, h);
        g.BindTexture(GL_TEXTURE_2D, tex);
        g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    };
    const int m = ed_max(10, H / 70);
    quad(e.tex_panel, m, m, e.pw, e.ph);
    if (dx >= 0 && dy >= 0) {
        const int x0 = ed_min(dx, px), x1 = ed_max(dx, px), y0 = ed_min(dy, py), y1 = ed_max(dy, py);
        quad(e.tex_dot, x0, y0, x1 - x0 + 1, 2);
        quad(e.tex_dot, x0, y1 - 1, x1 - x0 + 1, 2);
        quad(e.tex_dot, x0, y0, 2, y1 - y0 + 1);
        quad(e.tex_dot, x1 - 1, y0, 2, y1 - y0 + 1);
    }
    if (px >= 0 && py >= 0) quad(e.tex_ptr, px - 12, py - 12, 25, 25);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    g.Viewport(vp[0], vp[1], vp[2], vp[3]);
    g.ActiveTexture(static_cast<GLenum>(active));
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
    if (depth_write) st_depth_mask(true);
    if (cull) st_enable(GL_CULL_FACE, true);
    if (srgb) g.Enable(GL_FRAMEBUFFER_SRGB_);
    if (scissor) g.Enable(GL_SCISSOR_TEST_);
    if (stencil) g.Enable(GL_STENCIL_TEST_);
    if (depth_test) g.Enable(GL_DEPTH_TEST_);
}
