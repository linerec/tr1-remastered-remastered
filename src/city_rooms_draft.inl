// Premultiplied cards. The room has already written depth. No copy
// of its colour, separate light buffer or readback.
const char* const kDraftVs=R"GLSL(
layout(location=6) in vec4 a;
layout(location=7) in vec4 b;
layout(location=8) in uvec4 c;
layout(location=0) uniform vec4 deckOrigin;
layout(location=1) uniform vec4 axis;
out vec2 uv;
flat out vec3 ink;
void main() {
    const vec2 corners[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
    uv=corners[gl_VertexID];
    vec4 v=uintBitsToFloat(c);
    ink=vec3(a.w,b.w,v.w);
    vec3 p=a.xyz+b.xyz*uv.x+v.xyz*uv.y;
    if (a.w==10.) {
        vec3 e=(F.cam.xyz-deckOrigin.xyz)/434.;
        vec3 eye=vec3(dot(e.xz,axis.xy),e.y,dot(e.xz,axis.zw));
        float h=1.45+.81*uv.y;
        vec3 lamp=a.xyz+b.xyz*uv.x;
        p.xz=mix(lamp.xz,eye.xz,h/max(.05,eye.y+h));
        p.y=.013;
        if ((eye.z-a.z)*v.z<.34 || eye.y<.05) p.y=-80.;
    }
    vec3 rel=deckOrigin.xyz-F.cam.xyz+vec3(dot(axis.xy,p.xz),p.y,dot(axis.zw,p.xz))*434.;
    if (a.w==3. || a.w==4. || a.w==6. || a.w==7.) {
        rel-=vec3(dot(axis.xy,b.xz),b.y,dot(axis.zw,b.xz))*uv.x*434.;
        rel+=F.row[0].xyz*uv.x*b.x*434.;
    }
    gl_Position=clip_pos(rel);
}
)GLSL";
const char* const kDraftFs=R"GLSL(#version 450 core
in vec2 uv;
flat in vec3 ink;
layout(location=0) out vec4 out_;
void main() {
    int kind=int(ink.x);
    float r=dot(uv,uv), a=ink.y;
    if (kind==1) {
        vec3 paper=mix(vec3(.72,.63,.49),vec3(.51,.42,.31),ink.z);
        if (abs(uv.x+.64)<.09) paper*=vec3(.64,.21,.14);
        if (abs(uv.x)<.43 && abs(uv.y)<.67 && fract(uv.y*4.)<.31) paper*=.43;
        out_=vec4(paper*a,a);
    } else if (kind==2) {
        float k=.59*(1.-abs(uv.y))*(1.-smoothstep(-.55,1.,uv.x));
        k*=.91+.09*sin(93.*uv.x);
        out_=vec4(vec3(1.,.81,.49)*a*k,0.);
    } else if (kind==4) {
        float bloom=exp(-r*5.)*.21+exp(-r*35.)*.78+1.8*(1.-smoothstep(.006,.014,r));
        out_=vec4(vec3(1.,.80,.5)*a*bloom,0.);
    } else if (kind==5) {
        out_=vec4(vec3(.69,1.27,2.4)*a*max(0.,1.-r),0.);
    } else if (kind==6) {
        float lip=.74+.17*uv.x;
        if (abs(uv.y)>lip) discard;
        vec3 wax=abs(uv.x)<.34 ? vec3(.53,.086,.031) : vec3(.79,.73,.62);
        if (uv.x>.82) wax*=.53;
        wax*=.74+.26*uv.y+.06*sin(ink.z+uv.y*3.);
        out_=vec4(wax*a,a);
    } else if (kind==7 || kind==8) {
        float drop=kind==7 ? max(0.,1.-r) : max(0.,1.-abs(r-.75)*6.);
        out_=vec4(vec3(.64,.8,.92)*a*drop,0.);
    } else if (kind==9) {
        out_=vec4(0.,0.,0.,a*(1.-smoothstep(.78,1.,abs(uv.x)))*(1.-smoothstep(.02,1.,abs(uv.y))));
    } else if (kind==10) {
        float frame=abs(fract(uv.x*5.5+.5)-.5);
        float window=(1.-smoothstep(.3,.5,frame))*(1.-smoothstep(.27,1.,abs(uv.y)));
        float ripple=fract(52.982*fract(dot(floor(gl_FragCoord.xy),vec2(.06711,.00584))));
        out_=vec4(vec3(.98,.74,.44)*window*a*(.56+.62*ripple),0.);
    } else if (kind==3) {
        out_=vec4(vec3(1.,.88,.66)*a*max(0.,1.-r),0.);
    } else out_=vec4(0.,0.,0.,a*max(0.,1.-r)*max(0.,1.-r));
}
)GLSL";
void draw_draft(const rooms::House& h) {
    const auto& cards=st.platform.cards;
    if (cards.empty()) return;
    static_assert(sizeof(city::deep::Card)==sizeof(Rec),"same stride as the instances");
    gl.NamedBufferSubData(st.records,GLintptr(size_t(st.copies+kLoose)*sizeof(Rec)),GLintptr(cards.size()*sizeof(Rec)),cards.data());
    const float o[]={h.o[0],h.o[1],h.o[2],0}, axis[]={h.along[0],h.along[1],h.along[1],-h.along[0]};
    gl.ProgramUniform4fv(st.draft,0,1,o);
    gl.ProgramUniform4fv(st.draft,1,1,axis);
    gl.UseProgram(st.draft);
    gl.BindVertexArray(st.vao2);
    GLint mix[4];
    for (int i=0;i<4;++i) gl.GetIntegerv(GLenum(i<2 ? 0x80C9-i : 0x80CD-i),&mix[i]);
    gl.Disable(CULL);
    gl.Enable(BLEND);
    gl.DepthMask(0);
    gl.BlendFuncSeparate(1,0x0303,0,1);
    gl.DrawArraysInstancedBaseInstance(TRIS,0,6,GLsizei(cards.size()),st.copies+kLoose);
    gl.DepthMask(1);
    gl.BlendFuncSeparate(GLenum(mix[0]),GLenum(mix[1]),GLenum(mix[2]),GLenum(mix[3]));
    gl.Disable(BLEND);
    gl.Enable(CULL);
}
