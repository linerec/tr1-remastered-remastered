// The gallery in the frame: first of all props, because its evening lies over what the room has drawn, not over them.
#include "museum_play.h"
#include "museum_gl.inl"
#include "museum_scene.inl"
namespace gallery_pass {
void draw() {
    static unsigned long long done = kNever;
    static unsigned swept = 0;
    static MuseumScene scene;
    const auto now = frame_id();
    if (done == now || g_cam_frame != now || !g_level.ok || !game_in_level() || eng::two() || g_level.number != 0) return;
    done = now;
    museum::State s = museum::read();
    if (!s.on) return;
    if (const unsigned life = museum::life(); swept != life) {
        const int n = stages::clear_gallery();
        swept = life;
        if (n >= 0) museum::cleared(life);
        log("museum: %d pieces of the old tables and frames taken away", n);
        return;
    }
    scene.pass.ask(false, std::wstring(module_dir()) + L"\\trr_city\\museum.mus", trmod::log); // JOY net
    if (map_is_open()) return;
    const kit::V3 eye{g_fx.view[3], g_fx.view[7], g_fx.view[11]};
    const bool in = eye.x > museum::kX0 - 600 && eye.x < museum::kX1 + 600 && eye.z > museum::kZ0 - 600 && eye.z < museum::kZ1 + 900 && eye.y > -5200 && eye.y < -1000;
    const kit::V3 door{43.5f * 1024, -1900, 47 * 1024.f};
    if (!in && !(kit::length(eye - door) < 9 * 1024 && eye.z > 46 * 1024 && eye.y > -5200)) return;
    GLint previous = 0, array = 0, active = 0, bound = 0;
    g.GetIntegerv(0x8B8D, &previous); g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &array);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active); g.ActiveTexture(GL_TEXTURE0 + 7);
    g.GetIntegerv(0x8C1D, &bound);
    if (scene.pass.begin(s.korean)) {
        static GlState keep;
        keep = st();
        const bool depth = g.IsEnabled(0x0B71) != 0;
        if (!depth) g.Enable(0x0B71);
        st_enable(GL_CULL_FACE, false); st_enable(GL_BLEND, false); st_depth_mask(true);
        scene.pass.frame();
        kit::V3 head = eye;
        if (auto* it = tr1::lara_item()) {
            const auto* p = reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X);
            const auto joint = [&](int j) {
                const auto* m = reinterpret_cast<const int32_t*>(it + tr1::ITEM_JOINT_MATRICES + j * tr1::JOINT_STRIDE);
                return kit::V3{float(p[0]) + m[3] / 16384.f, float(p[1]) + m[7] / 16384.f, float(p[2]) + m[11] / 16384.f};
            };
            head = joint(14);
            const kit::V3 hip = joint(0);
            if (kit::length(head - hip) < 700 && kit::length(hip - eye) < 12000) {
                scene.pass.body(head + kit::V3{0, 40, 0}, hip, 74);
                scene.pass.body(head, head + kit::V3{0, -46, 0}, 48);
                scene.pass.body(joint(1), joint(2), 44); scene.pass.body(joint(2), joint(3), 32);
                scene.pass.body(joint(4), joint(5), 44); scene.pass.body(joint(5), joint(6), 32);
                scene.pass.body(joint(8), joint(9), 26);
            } else head = {float(p[0]), float(p[1]) - 680, float(p[2])};
        }
        s.time = museum::clock();
        scene.draw(s, g_fx.view, g_cam_proj, head, museum::ear(), [](int k) {
            if (k == 0) { st_enable(GL_BLEND, false); st_depth_mask(true); }
            if (k == 1) { st_depth_mask(false); st_enable(GL_BLEND, true); st_blend_func(0x0306, 0x0300); }
            if (k == 2) { st_depth_mask(false); st_enable(GL_BLEND, true); st_blend_func(0x0302, 0x0303); }
            if (k == 3) { st_blend_func(keep.src, keep.dst); st_enable(GL_BLEND, false); st_depth_mask(true); }
        });
        st_depth_mask(keep.depth_write); st_enable(GL_BLEND, keep.blend); st_enable(GL_CULL_FACE, keep.cull);
        if (!depth) g.Disable(0x0B71);
    }
    g.BindTexture(0x8C1A, GLuint(bound)); g.ActiveTexture(GLenum(active));
    g.BindVertexArray(GLuint(array)); g.UseProgram(GLuint(previous));
}
}  // namespace gallery_pass
