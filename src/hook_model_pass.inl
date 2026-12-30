// After the city and before the room finish, with the same depth as the room.
#define HOOK_LIVE
#include "hook_model_gl.inl"
#undef HOOK_LIVE
#include "rescue_sign.inl" // JOY rescue
namespace life_station {
using kit::V3;
using kit::Mat;
Mat frame(V3 origin,V3 along,V3 up){
    V3 x=kit::unit(along);
    if(kit::length(kit::cross(x,up))<.02f)up=std::abs(x.x)>.95f?V3{0,-1,0}:V3{1,0,0};
    const V3 z=kit::unit(kit::cross(up,x)),y=kit::cross(x,z);
    return {{{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}},origin};
}
Mat stowed(){
    auto it=tr1::lara_item();
    const auto* p=reinterpret_cast<const int32_t*>(it+tr1::ITEM_POS_X);
    const auto* m=reinterpret_cast<const int32_t*>(it+tr1::ITEM_JOINT_MATRICES+tr1::JOINT_TORSO*tr1::JOINT_STRIDE);
    const V3 joint{float(p[0])+m[3]/16384.f,float(p[1])+m[7]/16384.f,float(p[2])+m[11]/16384.f};
    const V3 side{m[0]/16384.f,m[4]/16384.f,m[8]/16384.f},up{-m[1]/16384.f,-m[5]/16384.f,-m[9]/16384.f};
    const V3 back=kit::cross(side,up);
    if(kit::dot(back,back)<.5f)return kit::move({0,1000000,0});
    return frame(joint+up*80+back*154,side*(-.74f)+up*.67f,side*.67f+up*.74f);
}
void draw(){
    static unsigned long long done=kNever;
    const auto now=frame_id();
    if(done==now || g_cam_frame!=now || !g_level.ok || !game_in_level() || map_is_open() || filmplay::live())return;
    done=now;
    const bool home=!eng::two() && g_level.number==0;
    constexpr V3 wall{44*1024-15,-1280,44.6f*1024};
    const V3 eye{g_fx.view[3],g_fx.view[7],g_fx.view[11]};
    const float distance=kit::length(wall-eye);
    const bool room=home && distance<11000 && eye.z<47*1024 && eye.x<wall.x;
    const bool church=home && kit::length(hook_model::bell-eye)<68000;
    const bool carry=(hook_kept::allowed(home) || (home && rescue::loan)) && tr1::lara_item() && !wheel_is_open(); // JOY rescue
    const auto sign=stationSign::signFrame(); // JOY rescue
    const bool nearSlip=home && kit::length(sign.t-eye)<13500;
    if(!room && !church && !carry && !nearSlip)return;
    static HookPass pass;
    GLint previous=0,array=0,active=0,bound=0;
    g.GetIntegerv(0x8B8D,&previous);g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&array);
    g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);g.ActiveTexture(GL_TEXTURE0+7);
    g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
    if(pass.begin(g_fx.view,g_cam_proj,quest_in_korean(),module_dir())){
        const auto state=st();
        const bool depth=g.IsEnabled(0x0B71)!=0;
        if(!depth)g.Enable(0x0B71);
        st_enable(GL_CULL_FACE,false);st_enable(GL_BLEND,false);st_depth_mask(true);
        const auto lod=[](float d){return d<1450?0:d<3500?1:2;};
        if(nearSlip)stationSign::stationBoard(pass,sign); // JOY rescue
        if(church){
            const auto sill=kit::move(hook_model::bell)*kit::scale(1,-1,1);
            pass.piece(hook_model::BellPull,sill);
            if(!hook_kept::has())pass.piece(hook_model::Beacon,sill*kit::move({490,252,179}));
        }
        if(carry){
            const auto p=hook_model::read();
            const Mat held=p.held?frame(p.palm,p.aim,p.up)*kit::move(hook_model::right*(-1.f)):stowed();
            pass.carried(held.t);
            if(kit::length(held.t-eye)<18000)pass.tool(held,lod(kit::length(held.t-eye)),p.spin,p.away,false);
            if(p.away)pass.piece(p.open?hook_model::Open:hook_model::Folded,frame(p.eye,p.flight,p.up),lod(kit::length(p.eye-eye)));
        }
        if(room){
            pass.display();
            const Mat at={{{0,0,-1},{0,-1,0},{-1,0,0}},wall};
            pass.exhibit(at,hook_kept::has(),lod(distance));
            st_depth_mask(false);st_enable(GL_BLEND,true);st_blend_func(0x0302,0x0303);
            pass.piece(hook_model::Glass,at);
            st_blend_func(state.src,state.dst);
        }
        st_depth_mask(state.depth_write);st_enable(GL_BLEND,state.blend);st_enable(GL_CULL_FACE,state.cull);
        if(!depth)g.Disable(0x0B71);
    }
    g.BindTexture(GL_TEXTURE_2D,GLuint(bound));g.ActiveTexture(GLenum(active));
    g.BindVertexArray(GLuint(array));g.UseProgram(GLuint(previous));
}
}
