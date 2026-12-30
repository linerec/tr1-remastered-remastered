#include "strip_gl.inl"
namespace strip_pass {
Pass pass;
void draw() {
    static unsigned long long shown=kNever;
    const auto frame=frame_id();
    if(shown==frame || g_cam_frame!=frame || !g_level.ok || !game_in_level() || eng::two() || g_level.number || map_is_open()) return;
    shown=frame;
    const float* view=g_fx.view;
    const auto eye=here(view[3],view[7],view[11]);
    auto craft=plane::read(strip::share());
    if(gap(eye,{0,0,109})>390 && (craft.phase==plane::Absent || gap(eye,craft.p)>350)) return;
    const auto& f=country::field();
    if(f.h.empty()) return;
    GLint prev=0,array=0,buffer=0;
    g.GetIntegerv(0x8B8D,&prev); g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&array); g.GetIntegerv(0x8894,&buffer);
    if(pass.init(f,country::field_serial())) {
        const GlState old=st();
        bool depth=g.IsEnabled(0x0B71)!=0;
        if(!depth) g.Enable(0x0B71);
        st_enable(GL_CULL_FACE,false);
        const auto& night=home_night::frame;
        const float air[]={night.veil[0],night.veil[1],night.veil[2],g_far_real[0]/m};
        pass.show(f,strip::read(strip::share()),craft,view,g_cam_proj,air,home_night::light.night,torch::burning?torch::read():torch::Beam{},[](int k) {
            st_depth_mask(!k); st_enable(GL_BLEND,k!=0);
            if(k) st_blend_func(k==1?1:0x302,k==1?1:0x303);
        });
        st_blend_func(old.src,old.dst);
        st_depth_mask(old.depth_write); st_enable(GL_BLEND,old.blend); st_enable(GL_CULL_FACE,old.cull);
        if(!depth) g.Disable(0x0B71);
    }
    g.BindBuffer(0x8892,GLuint(buffer)); g.BindVertexArray(GLuint(array)); g.UseProgram(GLuint(prev));
}
// The lamps' light in the fog, when the sky and the haze are drawn (post_pass). True: the new picture is in the framebuffer that is bound.
bool shine(GLuint depth,GLuint colour) { return pass.shine(depth,colour); }
}
