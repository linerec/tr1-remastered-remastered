// Drawer and chalk bay share a vertex buffer. The only changing texture
// is the sandwich of papers, replaced when a hand actually moves one.
struct SurveyPass {
    struct Range {int start=0,count=0;} ranges[door::Count];
    GLuint program=0,vao=0,tex=0,note=0;
    GLint object=-1,light=-1;
    int last=-1;
    bool tried=false;
    bool init(){
        if(tried)return program!=0;
        tried=true;
        const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 colour;
layout(location=4) in vec3 material;
uniform vec4 rows[3],model[3];
uniform mat4 projection;
uniform vec4 settings;
out vec3 P,N,C;
out vec2 st;
flat out int kind;
void main(){
    mat3 rot=transpose(mat3(model[0].xyz,model[1].xyz,model[2].xyz));
    P=rot*point+vec3(model[0].w,model[1].w,model[2].w);
    vec3 p=P-vec3(rows[0].w,rows[1].w,rows[2].w);
    gl_Position=projection*vec4(dot(rows[0].xyz,p),dot(rows[1].xyz,p),dot(rows[2].xyz,p),1.);
    if(settings.w< -1.5){
        float aspect=abs(projection[1][1]/projection[0][0]);
        vec2 halfSize=vec2(min(.46,.55*1.55/aspect),min(.55,.46*aspect/1.55));
        gl_Position=vec4(vec2(.95-halfSize.x,.16)+halfSize*(uv*2.-1.)*vec2(1.,-1.),0.,1.);
    }
    N=rot*norm;C=colour;kind=int(material.z*255.+.5);st=uv;
}
)GLSL";
        // Every colour here is one for the eye. The game's picture encodes what it is given, so there it is taken back first.
#ifdef SURVEY_HOME
        const std::string head="#version 330 core\nvec4 told(vec4 c){return vec4(pow(max(c.rgb,0.),vec3(2.2)),c.a);}\n";
#else
        const std::string head="#version 330 core\nvec4 told(vec4 c){return c;}\n";
#endif
        const char* fs=R"GLSL(
in vec3 P,N,C;
in vec2 st;
flat in int kind;
uniform vec4 settings;
uniform sampler2D sheet;
out vec4 frag;
float hash(vec2 a){vec3 b=fract(vec3(a.xyx)*vec3(.1031,.103,.0973));b+=dot(b,b.yzx+33.33);return fract((b.x+b.y)*b.z);}
float grit(vec2 a){
    vec2 q=floor(a),f=fract(a);f=f*f*(3.-2.*f);
    return mix(mix(hash(q),hash(q+vec2(1,0)),f.x),mix(hash(q+vec2(0,1)),hash(q+1.),f.x),f.y);
}
void main(){
    if(kind==9){frag=told(texture(sheet,st));return;}
    if(kind==6){frag=told(vec4(C*1.65,1.));return;}
    vec3 p=(P-settings.xyz)*vec3(1.,-1.,1.),n=normalize(N)*vec3(1.,-1.,1.);
    if(settings.w<0.){frag=told(vec4(C*.84,1.));return;}
    float day=settings.w;
    vec3 a=abs(n);
    vec2 t=a.y>.8?p.xz:a.x>a.z?p.zy:p.xy;
    vec3 base=C;
    if(kind==12 || kind==10 || kind==11){
        if(kind==11)t=vec2(p.z,790.*atan(p.x,p.y-960.));
        vec2 size=kind==10?vec2(410.,274.):vec2(174.,44.);
        float wear=grit(t*.04);
        vec2 u=(t+wear*2.)/size;
        u.x+=.5*mod(floor(u.y),2.);
        float value=hash(floor(u));
        vec2 d=(.5-abs(fract(u)-.5))*size;
        float gap=min(d.x,d.y),aa=clamp(.55*length(fwidth(t)),.7,14.);
        float edge=1.-smoothstep(1.5-aa,1.5+aa,gap);
        float face=.81+.25*value+.15*wear+.18*(grit(t*.37)-.5)+.15*(grit(t*.007)-.5);
        face+=.2*(1.-smoothstep(0.,5.+aa,d.y))*(fract(u.y)-.5);
        base*=mix(vec3(face)+vec3(.06,0.,-.05)*(value-.5),vec3(.57,.55,.52),edge);
    }
    float exterior=smoothstep(940.,1024.,max(abs(p.x),p.y-955.));
    float nearDoor=smoothstep(570.,940.,p.x)*(1.-smoothstep(350.,900.,abs(p.z-3155.)));
    float sun=max(exterior,nearDoor);
    float aperture=min(abs(p.z-1080.),abs(p.z-2160.));
    float spill=(1.-smoothstep(135.,600.,aperture))*(1.-smoothstep(0.,1000.,abs(p.y-655.)))*smoothstep(-900.,900.,p.x);
    vec3 intensity=vec3(.165,.178,.21)+day*.063+vec3(.46,.65,.89)*(.18+.82*day)*(sun+spill*.57);
    for(int i=0;i<3;i++){
        vec3 l=vec3(-195.,1247.,970.+780.*float(i))-p;
        float dist=length(l);
        float v=.23+.77*abs(dot(n,l/max(dist,1.)));
        intensity+=vec3(1.27,.89,.54)*v*(1.-.91*exterior)/(1.+dot(l,l)/421000.);
    }
    float ao=smoothstep(0.,132.,min(abs(p.x-800.),abs(p.x+800.)));
    intensity*=mix(.75,1.,max(ao,a.x));
    intensity*=mix(.65,1.,max(smoothstep(0.,108.,p.y),a.y));
    if(p.z<558.)intensity+=vec3(.38,.25,.11);
    if(p.y<13.){
        float pool=.5+.5*cos((p.z-970.)*.008055);
        intensity*=mix(.54,1.,smoothstep(.0,.9,pool+day*.42));
        float shadow=length((p.xz-vec2(658.,1970.))/vec2(290.,630.));
        intensity*=.65+.35*smoothstep(.44,1.03,shadow);
    }

    frag=told(vec4(base*intensity,1.));
}
)GLSL";
        GLuint v=compile(GL_VERTEX_SHADER,vs,"Survey",0),f=compile(GL_FRAGMENT_SHADER,(head+fs).c_str(),"Watch room",0);
        if(!v || !f)return false;
        GLuint q=g.CreateProgram();g.AttachShader(q,v);g.AttachShader(q,f);g.LinkProgram(q);
        g.DeleteShader(v);g.DeleteShader(f);
        GLint ok=0;g.GetProgramiv(q,GL_LINK_STATUS,&ok);
        if(!ok){g.DeleteProgram(q);return false;}
        program=q;
        object=g.GetUniformLocation(q,"model");
        light=g.GetUniformLocation(q,"settings");
        std::vector<kit::Vertex> data;
        for(int k=0;k<door::Count;++k){
            auto m=door::build(door::Part(k));
            ranges[k]={int(data.size()),int(m.i.size())};
            for(auto i:m.i)data.push_back(m.v[i]);
        }
        GLint saved=0;GLuint buffer=0;
        g.GetIntegerv(0x8894,&saved);
        g.GenVertexArrays(1,&vao);g.BindVertexArray(vao);
        g.GenBuffers(1,&buffer);g.BindBuffer(0x8892,buffer);
        g.BufferData(0x8892,ptrdiff_t(data.size()*sizeof(kit::Vertex)),data.data(),0x88e4);
        auto attr=[](GLuint k,int size,GLenum type,int norm,size_t offset){
            g.EnableVertexAttribArray(k);
            g.VertexAttribPointer(k,size,type,GLboolean(norm),32,reinterpret_cast<void*>(offset));
        };
        attr(0,3,0x1406,0,0);attr(1,3,0x1400,1,12);attr(2,2,0x1406,0,16);
        attr(3,3,0x1401,1,24);attr(4,3,0x1401,1,28);
        g.BindBuffer(0x8892,GLuint(saved));
        g.GenTextures(1,&tex);
        g.GenTextures(1,&note);
        g.BindTexture(GL_TEXTURE_2D,note);
        g.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,512,400,0,GL_RGBA,GL_UNSIGNED_BYTE,door::pencil());
        g.TexParameteri(GL_TEXTURE_2D,0x2801,g.GenerateMipmap?0x2703:0x2601);
        if(g.GenerateMipmap)g.GenerateMipmap(GL_TEXTURE_2D);
        const GLint unit=7;
        g.ProgramUniform1iv(program,g.GetUniformLocation(program,"sheet"),1,&unit);
        return true;
    }
    void piece(door::Part id,const kit::Mat& m){
        const float r[]={m.m[0][0],m.m[0][1],m.m[0][2],m.t.x,m.m[1][0],m.m[1][1],m.m[1][2],m.t.y,
                         m.m[2][0],m.m[2][1],m.m[2][2],m.t.z};
        g.ProgramUniform4fv(program,object,3,r);
        g.DrawArraysInstanced(GL_TRIANGLES,ranges[id].start,ranges[id].count,1);
    }
    void draw(const float* rows,const float* proj,kit::Mat root,door::View s,bool lamp){
        using namespace kit;
        if(!init())return;
        g.UseProgram(program);g.BindVertexArray(vao);
        g.ProgramUniform4fv(program,g.GetUniformLocation(program,"rows"),3,rows);
        g.ProgramUniformMatrix4fv(program,g.GetUniformLocation(program,"projection"),1,0,proj);
        const float params[]={root.t.x,root.t.y,root.t.z,lamp?-1.f:s.day?1.f:0.f};
        g.ProgramUniform4fv(program,light,1,params);
        if(lamp){
            g.BindTexture(GL_TEXTURE_2D,tex);
            const auto a=s.paper;
            const int id=((((a.dx+8)*20+(a.dz+8))*4+a.turn)*2+a.reverse)*4+2*a.lamp+s.working;
            if(id!=last){
                last=id;
                const auto bytes=door::image(a,s.working,a.fits());
                g.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,door::pixels,door::pixels,0,GL_RGBA,GL_UNSIGNED_BYTE,bytes);
                g.TexParameteri(GL_TEXTURE_2D,0x2801,g.GenerateMipmap?0x2703:0x2601);
                if(g.GenerateMipmap)g.GenerateMipmap(GL_TEXTURE_2D);
            }

            piece(door::Glass,root);
            if(s.drawer)piece(door::Drawer,root);
            return;
        }
        piece(door::Stone,root);
        const auto panel=door::hinge(s.angle);
        piece(door::Panel,root*panel);
        if(s.seated)piece(door::Broom,root*move({door::socketX,door::socketY,door::jamb-425})*rx(90*kDeg));
        else piece(door::Broom,root*move({-772,685,810})*ry(90*kDeg)*rz(181*kDeg));
        piece(door::Counter,root*move({0,713-700*s.angle,0}));
        if(s.angle>0){g.BindTexture(GL_TEXTURE_2D,note);piece(door::Meal,root);}
        if(s.revealed || s.angle>0 || s.seated || s.focus>=0)for(int i=0;i<7;++i){
            bool down=false;
            for(int j=0;j<s.pressed;++j)if(door::sweep[j]==i)down=true;
            const float x=float(door::brickX(i)),y=float(door::brickY(i));
            const Mat at=std::abs(i-3)<=1?panel*move({x+door::throat,y,0}):move({x,y,door::jamb});
            piece(down?door::Down:s.focus==i?door::Point:door::Plate,root*at*move({0,0,down?-18.f:0.f}));
        }
        if(s.dust>0)piece(door::Dust,root*move({0,550*s.dust*s.dust-310,door::jamb+34}));
        if(s.chalk&1)piece(door::Chalk,root*move({1039,397,door::outer})*ry(90*kDeg));
        if(s.chalk&2)piece(door::Chalk,root*move({-785,397,door::inner})*ry(90*kDeg));
    }
};
#ifdef SURVEY_HOME
namespace survey_draw {
void draw(){
    static unsigned long long done=kNever;
    const auto now=frame_id();
    if(done==now || g_cam_frame!=now || !g_level.ok || !game_in_level() || map_is_open() ||
       filmplay::live() || images::peeking() || wheel_is_open() || eng::two() || g_level.number!=0)return;
    done=now;
    const kit::V3 eye{g_fx.view[3],g_fx.view[7],g_fx.view[11]};
    const kit::Mat glass=door::table();
    const bool lamp=kit::length(eye-glass.t)<8300;
    if(!lamp && kit::length(eye-door::foot)>32000)return;
    auto view=door::read();
    if(!view.enabled)return;
    static SurveyPass pass;
    GLint previous=0,array=0,active=0,bound=0;
    g.GetIntegerv(0x8B8D,&previous);g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&array);
    g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);g.ActiveTexture(GL_TEXTURE0+7);
    g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
    const auto state=st();
    const bool depth=g.IsEnabled(0x0B71)!=0;
    if(!depth)g.Enable(0x0B71);
    st_enable(GL_CULL_FACE,false);st_enable(GL_BLEND,false);st_depth_mask(true);
    const auto root=lamp?glass:kit::move(door::foot)*kit::scale(1,-1,1);
    pass.draw(g_fx.view,g_cam_proj,root,view,lamp);
    if(lamp && view.inspecting && pass.program){
        // A readable copy in the margin. Orbit and the world projection
        // stay untouched. The same two masks are on the glass itself.
        g.Disable(0x0B71);st_depth_mask(false);
        const float zoom[]={0,0,0,-2};
        g.ProgramUniform4fv(pass.program,pass.light,1,zoom);
        pass.piece(door::Glass,glass);
        g.Enable(0x0B71);
    }
    st_depth_mask(state.depth_write);st_enable(GL_BLEND,state.blend);st_enable(GL_CULL_FACE,state.cull);
    if(!depth)g.Disable(0x0B71);
    g.BindTexture(GL_TEXTURE_2D,GLuint(bound));g.ActiveTexture(GLenum(active));
    g.BindVertexArray(GLuint(array));g.UseProgram(GLuint(previous));
}
}
#endif
