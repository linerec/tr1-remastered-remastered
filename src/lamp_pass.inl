#include "lamp_gl.inl"
#include "print1908.inl"
namespace guard_case {
void draw(){
    static unsigned long long done=kNever;
    auto now=frame_id();
    if(done==now || g_cam_frame!=now || !g_level.ok || !game_in_level() || map_is_open() ||
       filmplay::live() || images::peeking() || wheel_is_open())return;
    done=now;
    print1908::picture.enter(!eng::two() && g_level.number==0,module_dir());
    constexpr kit::V3 wall{44*1024-15,-1280,45.74f*1024};
    const kit::V3 eye{g_fx.view[3],g_fx.view[7],g_fx.view[11]};
    const float distance=kit::length(wall-eye);
    const bool room=!eng::two() && g_level.number==0 && distance<9100 && eye.z<47*1024 && eye.x<wall.x;
    if(!room && !lamp::link().selected)return;
    const auto p=lamp::snapshot();
    bool display=room && lamp_kept::has(lamp_kept::Left) && !lamp_kept::has();
    if(!room && !p.lit)return;
    static LampPass pass;
    GLint previous=0,array=0;
    g.GetIntegerv(0x8B8D,&previous);g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&array);
    if(pass.begin(g_fx.view,g_cam_proj,p.seconds,p.rest,p.power)){
        const auto state=st();
        const bool depth=g.IsEnabled(0x0B71)!=0;
        if(!depth)g.Enable(0x0B71);
        st_enable(GL_CULL_FACE,false);st_enable(GL_BLEND,false);st_depth_mask(true);
        const auto lod=[](float d){return d<980?0:d<1900?1:2;};
        const kit::Mat at={{{0,0,-1},{0,-1,0},{-1,0,0}},wall};
        const auto stand=at*kit::move({0,472,112})*kit::ry(.31f);
        int cut=lod(kit::length(p.lamp.t-eye));
        if(p.visitor)pass.piece(lamp_model::Stranger,p.stranger);
        pass.dim=p.dim;
        if(p.lit)pass.solid(p.lamp,cut);
        pass.dim=1;
        if(room){
            pass.still=.64f;pass.strength=display?1.f:0.f;
            pass.piece(lamp_model::Case,at);
            print1908::picture.draw(pass,at,g_fx.view,g_cam_proj);
            if(display)pass.solid(stand,lod(distance));
        }
        st_depth_mask(false);st_enable(GL_BLEND,true);st_blend_func(0x0302,0x0303);
        if(display)pass.piece(lamp_model::Flutes,stand,lod(distance));
        if(room)pass.piece(lamp_model::Pane,at*kit::move({0,0,32*p.rattle}));
        pass.still=p.rest;pass.strength=p.power;
        pass.dim=p.dim;
        if(p.lit)pass.piece(lamp_model::Flutes,p.lamp,cut);
        pass.dim=1;
        for(int i=0;i<p.count;++i)pass.piece(i<p.prints?lamp_model::Sole:lamp_model::Trace,p.marks[i]);
        st_blend_func(state.src,state.dst);st_depth_mask(state.depth_write);
        st_enable(GL_BLEND,state.blend);st_enable(GL_CULL_FACE,state.cull);
        if(!depth)g.Disable(0x0B71);
    }
    g.BindVertexArray(GLuint(array));g.UseProgram(GLuint(previous));
}
}
