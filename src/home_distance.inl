// A low-detail exterior behind the original HD rooms. Uses level geometry,
// never the previous frame. The normal scene wins the depth test.
namespace distance_view {
struct State {
    GLuint q=0, vao=0, vertices=0, elements=0, atlas=0;
    GLint eye=-1, projection=-1, tile=-1, light=-1, mist=-1, scene=-1, thin=-1, wide=-1;
    unsigned built=0;
    unsigned long long noted=kNever;
    bool tried=false;
};
State state;

void note(unsigned long long frame) {
    if (state.noted==frame || !st().depth_write || st().blend) return;
    GLint active=0, texture=0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
    g.ActiveTexture(GL_TEXTURE0);
    g.GetIntegerv(0x8C1D,&texture); // GL_TEXTURE_BINDING_2D_ARRAY
    g.ActiveTexture(GLenum(active));
    if (texture>0) {
        state.atlas=GLuint(texture);
        state.noted=frame;
    }
}

const char* const vs=R"GLSL(#version 430 core
layout(location=0) in vec4 pos;
layout(location=1) in vec4 sun;
layout(location=2) in vec4 ambient;
uniform vec4 eye[4], tile;
uniform mat4 projection;
out vec3 uv, tint, meadow; // JOY strip
out float dist, up;
flat out float nearLimit;
void main() {
    vec3 rel = pos.xyz + tile.xyz - vec3(eye[0].w,eye[1].w,eye[2].w);
    meadow=pos.xyz+tile.xyz; // JOY strip
    dist=length(rel);
    up=rel.y;
    nearLimit=tile.w;
    vec3 view=vec3(dot(rel,eye[0].xyz),dot(rel,eye[1].xyz),dot(rel,eye[2].xyz));
    // Move away on the same eye ray: original detail and its relief
    // still occlude this surface, even at a shallow angle.
    gl_Position=projection*vec4(view*(1.012+195./max(dist,1.)),1.);
    uv=vec3(sun.w,ambient.w,pos.w);
    tint=clamp(ambient.rgb+sun.rgb*.66,.14,1.38);
}
)GLSL";
const char* const fs="#version 430 core\n" AIR_LAW R"GLSL(
layout(binding=0) uniform sampler2DArray rooms;
layout(binding=31) uniform sampler2D worldDepth;
uniform vec4 light, mist, scene, thin, wide;
in vec3 uv, tint, meadow; // JOY strip
in float dist, up;
flat in float nearLimit;
out vec4 frag;
void main() {
    if(abs(meadow.x-3584.)<4608. && abs(meadow.z-105472.)<1450. && meadow.y<365.+.063*meadow.x) discard; // JOY strip
    if (dist<nearLimit || dist>mist.a*(1.+2.*wide.y)) discard;
    // The native scene owns every occupied pixel. Never redraw street
    // detail on a slightly different depth grid at an intersection.
    if (scene.z>.5 && texelFetch(worldDepth,ivec2(gl_FragCoord.xy-scene.xy),0).r<.9999999) discard;
    vec4 base=texture(rooms,uv);
    if (base.a<.48) discard;
    vec3 c=base.rgb*tint*.85;
    c=mix(c,vec3(.75,.8,.85),.67*light.y);
    c*=mix(vec3(1.),vec3(.055,.084,.14),light.x)*(1.-.16*light.z);
    float fade=exp(-dist/max(light.w,1.))*(1.-smoothstep(.86*mist.w,.98*mist.w,dist));
    fade=mix(fade,air_left(air_way(dist,wide.x-up,thin),thin),wide.y);
    // The post pass adds the sky haze using this depth, exactly once.
    frag=vec4(mix(mist.rgb,c,fade),1.);
}
)GLSL";
// The colour of the air. The finish subtracts rk_horizon(uHazeC) before applying the sky: use exactly that linear colour
// rather than the volumetric fog.
void air(float* rgb) {
    const auto& sun=home_night::light;
    const float hue[]={1.f-.955f*sun.night+.20f*sun.amber,1.f-.925f*sun.night+.044f*sun.amber,
                       1.f-.85f*sun.night-.012f*sun.amber};
    const auto& atm=home_sky::st.haze;
    for (int i=0;i<3;++i) rgb[i]=g_sky.fog[i]*(atm[3]>.5f?1.f:hue[i]);
    if (atm[3]>.5f) home_sky::tint(rgb);
}

void draw(unsigned long long frame, bool copy) {
    auto& s=state;
    auto& a=g_level.distant;
    // From the town no room of the estate may be drawn at all this frame: its pictures are still those of the walk there.
    const float wide=wide_air().wide[1];
    if (a.tiles.empty() || g_level.fog_rooms.size()<253 || (s.noted!=frame && (wide<=0.f || s.built!=g_land_level)) ||
        !s.atlas || g_cam_frame!=frame || g_far_in>.98f) return;
    if (!s.tried) {
        s.tried=true;
        const std::string v=vs, f=fs;
        const StageSrc stages[]={{GL_VERTEX_SHADER,&v},{GL_FRAGMENT_SHADER,&f}};
        s.q=ocean::link(stages,2,"Home exterior");
        if (!s.q) return;
        s.eye=g.GetUniformLocation(s.q,"eye[0]");
        s.tile=g.GetUniformLocation(s.q,"tile");
        s.projection=g.GetUniformLocation(s.q,"projection");
        s.light=g.GetUniformLocation(s.q,"light");
        s.mist=g.GetUniformLocation(s.q,"mist");
        s.scene=g.GetUniformLocation(s.q,"scene");
        s.thin=g.GetUniformLocation(s.q,"thin");
        s.wide=g.GetUniformLocation(s.q,"wide");
        g.GenVertexArrays(1,&s.vao);
        g.GenBuffers(1,&s.vertices);
        g.GenBuffers(1,&s.elements);
    }
    if (!s.q || !s.vao || !s.vertices || !s.elements) return;
    GLint program=0, vao=0, active=0, atlas=0;
    g.GetIntegerv(0x8B8D,&program);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
    g.ActiveTexture(GL_TEXTURE0);
    g.GetIntegerv(0x8C1D,&atlas);
    g.BindTexture(GL_TEXTURE_2D_ARRAY_,s.atlas);
    g.BindVertexArray(s.vao);
    if (s.built!=g_land_level) {
        GLint buf=0;
        g.GetIntegerv(0x8894,&buf);
        constexpr int stride=sizeof(DistantScene::Vertex);
        g.BindBuffer(0x8892,s.vertices);
        g.BufferData(0x8892,ptrdiff_t(a.vertices.size()*stride),a.vertices.data(),0x88E4);
        g.BindBuffer(0x8893,s.elements);
        g.BufferData(0x8893,ptrdiff_t(a.indices.size()*4),a.indices.data(),0x88E4);
        g.VertexAttribPointer(0,4,GL_FLOAT,0,stride,nullptr);
        g.VertexAttribPointer(1,4,0x1401,1,stride,reinterpret_cast<void*>(16));
        g.VertexAttribPointer(2,4,0x1401,1,stride,reinterpret_cast<void*>(20));
        for (int i=0;i<3;++i) g.EnableVertexAttribArray(i);
        g.BindBuffer(0x8892,GLuint(buf));
        s.built=g_land_level;
        log("rock: exterior atlas %u, %zu triangles",s.atlas,a.indices.size()/3);
        std::vector<DistantScene::Vertex>().swap(a.vertices);
        std::vector<uint32_t>().swap(a.indices);
    }
    const bool blend=st().blend, cull=st().cull, write=st().depth_write;
    const bool depth=g.IsEnabled(GL_DEPTH_TEST_)!=0;
    if (blend) st_enable(GL_BLEND,false);
    if (cull) st_enable(GL_CULL_FACE,false);
    if (!write) st_depth_mask(true);
    if (!depth) g.Enable(GL_DEPTH_TEST_);
    const auto& time=home_night::frame;
    const float light[]={home_night::light.night,time.cover,time.rain.rate,g_far_real[0]};
    float mist[]={0,0,0,g_far_reach};
    air(mist);
    g.UseProgram(s.q);
    g.ProgramUniform4fv(s.q,s.eye,4,g_fx.view);
    g.ProgramUniformMatrix4fv(s.q,s.projection,1,0,g_cam_proj);
    g.ProgramUniform4fv(s.q,s.light,1,light);
    g.ProgramUniform4fv(s.q,s.mist,1,mist);
    const float scene[]={float(g_sc.vp[0]),float(g_sc.vp[1]),copy?1.f:0.f,0.f};
    g.ProgramUniform4fv(s.q,s.scene,1,scene);
    g.ProgramUniform4fv(s.q,s.thin,1,wide_air().thin);
    g.ProgramUniform4fv(s.q,s.wide,1,wide_air().wide);
    // In a street the native portal pass owns the full near field.
    // Only expand the fallback downwards when the camera rises above roofs.
    const float high=(std::max)(0.f,(std::min)(1.f,(-g_fx.view[7]-6000.f)/12000.f));
    // A missing reflection buffer must not move the exterior cutoff
    // by 72 blocks. The biased depth test still protects nearby solids.
    const float street=24576.f;
    for (const auto& range:a.tiles) {
        const auto& room=g_level.fog_rooms[range.room];
        if (!(room.flags&256)) continue;
        const float p[]={room.rx+range.center[0]-g_fx.view[3],range.center[1]-g_fx.view[7],
                         room.rz+range.center[2]-g_fx.view[11]};
        const float reach=g_far_reach*(1.f+2.f*wide)+range.radius;
        const float r2=p[0]*p[0]+p[1]*p[1]+p[2]*p[2];
        const bool church=range.room==86 && room.rx==105*1024 && room.rz==75*1024;
        const float band=church ? 8192.f : street;
        const float nearLimit=band+(4608.f-band)*high;
        const float inner=nearLimit-range.radius;
        if (r2>reach*reach || (inner>0 && r2<inner*inner)) continue;
        auto axis=[&](int i) { const float* v=g_fx.view+i*4; return p[0]*v[0]+p[1]*v[1]+p[2]*v[2]; };
        const float front=-axis(2);
        if (front < -range.radius) continue;
        // Skip whole sections behind or beside a symmetric camera.
        const float side=front+range.radius;
        if (g_cam_proj[8]==0 && g_cam_proj[9]==0 &&
            ((fabsf(axis(0))-range.radius)*fabsf(g_cam_proj[0])>side ||
             (fabsf(axis(1))-range.radius)*fabsf(g_cam_proj[5])>side)) continue;
        const float tile[]={float(room.rx),0.f,float(room.rz),nearLimit};
        g.ProgramUniform4fv(s.q,s.tile,1,tile);
        g.DrawElements(GL_TRIANGLES,GLsizei(range.last-range.first),GL_UNSIGNED_INT,
                       reinterpret_cast<const void*>(range.first*4));
    }
    if (!depth) g.Disable(GL_DEPTH_TEST_);
    if (!write) st_depth_mask(false);
    if (cull) st_enable(GL_CULL_FACE,true);
    if (blend) st_enable(GL_BLEND,true);
    g.BindVertexArray(GLuint(vao));
    g.BindTexture(GL_TEXTURE_2D_ARRAY_,GLuint(atlas));
    g.ActiveTexture(GLenum(active));
    g.UseProgram(GLuint(program));
}
} // namespace distance_view
