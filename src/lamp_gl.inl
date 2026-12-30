// Shared with the turntable. Coordinates inside the lamp are y up.
struct LampPass {
    struct Range {int first=0,count=0;} ranges[3][lamp_model::Parts]{};
    GLuint vao=0,program=0,buffer=0;
    GLint view=-1,projection=-1,part=-1,flow=-1,air=-1;
    bool tried=false;
    float time=0,still=0,strength=1,dim=1;
    bool init(){
        if(tried)return program!=0;
        tried=true;
        if(!g.GenVertexArrays || !g.GenBuffers || !g.VertexAttribPointer || !g.DrawArraysInstanced)return false;
        const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 colour;
layout(location=4) in vec3 material;
uniform vec4 rows[3],model[3];
uniform mat4 projection;
uniform vec4 state;
out vec3 eye,N,C,K,P;
out vec2 st;
void main(){
    mat3 rot=transpose(mat3(model[0].xyz,model[1].xyz,model[2].xyz));
    vec3 q=point;
    if(state.x==1.){
        float h=(q.y-47.)/27.,t=state.y;
        q.xz+=h*h*vec2(2.*sin(t*8.+h)+sin(t*17.),1.8*cos(9.*t+h));
        q.y=47.+(q.y-47.)*(.91+.07*sin(19.*t)+.05*cos(7.*t))*state.w;
    }
    vec3 p=rot*q+vec3(model[0].w,model[1].w,model[2].w)-vec3(rows[0].w,rows[1].w,rows[2].w);
    gl_Position=projection*vec4(dot(rows[0].xyz,p),dot(rows[1].xyz,p),dot(rows[2].xyz,p),1.);
    eye=-p;N=rot*norm;C=colour;K=material;P=point;st=uv;
}
)GLSL";
        const char* fs=R"GLSL(#version 330 core
in vec3 eye,N,C,K,P;
in vec2 st;
out vec4 frag;
uniform vec4 state,model[3],air;
float salt(vec3 p){
    p=fract(p*.1031);
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float grain(vec3 p){
    vec3 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(mix(salt(i),salt(i+vec3(1,0,0)),f.x),mix(salt(i+vec3(0,1,0)),salt(i+vec3(1,1,0)),f.x),f.y),
               mix(mix(salt(i+vec3(0,0,1)),salt(i+vec3(1,0,1)),f.x),mix(salt(i+vec3(0,1,1)),salt(i+1.),f.x),f.y),f.z);
}
void main(){
    vec3 n=normalize(N),v=normalize(eye);
    int id=int(state.x+.5);
    float t=state.y,heat=state.z;
    vec3 flame=mix(vec3(.52,.86,1.),vec3(1.,.78,.46),heat);
    flame=mix(flame,mix(vec3(1.,.60,.24),vec3(1.,.74,.40),heat)*1.25,air.y);
    float power=state.w*(.96+.04*sin(21.*t)+.02*cos(34.*t));
    if(id==1){
        float h=(P.y-47.)/27.;
        float line=pow(abs(dot(n,v)),1.6);
        vec3 wick=vec3(.09,.23,.59)*mix(1.,.7,heat);
        vec3 tip=mix(flame*.78,vec3(1.33),line*.84+.16);
        frag=vec4(mix(wick,tip,smoothstep(.01,.29,h+.11*line)),1.);return;
    }
    float rim=pow(1.-min(1.,abs(dot(n,v))),3.);
    vec3 r=reflect(-v,n);
    float window=smoothstep(.87,.97,cos(15.*r.x+1.8*r.y));
    if(id==2){
        if(dot(n,v)<0.)discard;
        float a=atan(P.x,P.z),rib=cos(48.*a);
        vec3 axis=normalize(vec3(model[0].y,model[1].y,model[2].y));
        vec3 radial=vec3(P.x,0,P.z);
        vec3 ray=vec3(dot(model[0].xyz,radial),dot(model[1].xyz,radial),dot(model[2].xyz,radial));
        float d=length(cross(ray+axis*(P.y-58.),v));
        float side=abs(dot(cross(ray,v),axis));
        float corona=exp(-.067*d);
        float pocks=grain(P*.23)+.31*salt(floor(P*2.));
        float grime=smoothstep(.65,1.23,pocks)*smoothstep(63.,98.,P.y);
        float lip=1.-smoothstep(24.,32.,P.y)+smoothstep(82.,100.,P.y);
        float bevel=smoothstep(.63,.99,cos(48.*a+1.3))*(.4+.6*grain(P*.25));
        float wash=.36+.18*rim+.12*rib+.15*lip+.11*grime;
        float ghost=pow(max(0.,cos(a*48.+1.)),6.)*(.4+.6*grain(P*.18));
        wash+=.19*ghost;
        vec3 glow=flame*((1.9*corona+.46*exp(-.109*side)+.095*(1.+rib))*(1.-.6*lip))*power;
        vec3 pane=(vec3(.13,.19,.20)+.13*window+.14*rim+.31*bevel+.21*ghost)*mix(vec3(1.),vec3(.62,.40,.19),air.y);
        frag=vec4((pane+glow)*(.86+.23*pocks-.45*grime),wash+.29*corona);return;
    }
    if(id==4){frag=vec4(mix(vec3(.39,.52,.56),vec3(.42,.33,.22),air.y),.043+rim*.18+window*.048);return;}
    if(id>=6){frag=vec4(mix(vec3(.52,.83,1.),vec3(1.,.66,.30),air.y),.35*power);return;}
    if(id==5){
        float seam=1.-smoothstep(0.,2.4,abs(P.x));
        vec3 wool=vec3(.031,.042,.052)*(.7+.21*n.x+.14*salt(floor(P)));
        frag=vec4(wool+vec3(.06,.1,.12)*rim*.43-seam*.009,1.);return;
    }
    if(dot(n,v)<0.)n=-n;
    vec3 sun=normalize(vec3(-.49,-.71,.45)),cool=normalize(vec3(.83,-.2,-.32));
    float scale=max(length(dFdx(P)),length(dFdy(P)));
    float fine=mix(salt(floor(P*4.)),.5,smoothstep(.16,1.8,scale));
    float stain=grain(P*.19)+.33*grain(P*.61)+.19*fine;
    vec3 base=C;
    float rough=K.x;
    if(id==0){
        float patina=smoothstep(.91,1.22,stain);
        base=mix(base,vec3(.49,.28,.15),patina*.65);
        base*=.69+.61*fine;
        rough+=.16*(.5-fine);
        if(K.z>.034)base=mix(base,vec3(.59,.46,.31),smoothstep(.31,.98,stain));
        float soot=smoothstep(125.,159.,P.y)*(1.-smoothstep(165.,178.,P.y));
        base*=1.-soot*(.31+.21*sin(20.*atan(P.x,P.z)));
        window*=.17*stain;
        n=normalize(n+.095*(vec3(fine,stain,.65)-.62));
        r=reflect(-v,n);
    }else if(id==3){
        float light=exp(-.008*length(P-vec3(0,531,112)))*power;
        base*=.76+.38*fine+.28*grain(P*vec3(.03,.6,.3));
        if(P.y>468. && P.y<473. && P.z<188.)base*=mix(.28,1.,smoothstep(36.,62.,length(P.xz-vec2(0,112)))*power+1.-power);
        base+=flame*light*.46;window*=.16;
    }
    float key=max(0.,dot(n,sun)),edge=max(0.,dot(n,cool));
    float bar=pow(max(0.,dot(r,sun)),16.)+.52*pow(max(0.,dot(r,cool)),11.);
    float glint=pow(max(0.,dot(n,normalize(sun+v))),mix(165.,14.,rough));
    vec3 lit=base*(.32+.67*key+.35*edge-.12*n.y);
    lit+=mix(vec3(.85,.94,1.),vec3(1.,.83,.56),C.r)*(.48*bar+.48*glint+.19*window+.39*rim)*(1.-rough);
    if(id==0 && K.z<.034)lit+=flame*power*(.19*exp(-.085*length(P-vec3(0,58,0)))+.06*rim);
    if(id==3)lit=pow(max(lit,0.),vec3(2.2));                            // the case: painted for the eye, and the picture encodes it again
    frag=vec4(lit*air.x,1.);
}
)GLSL";
        GLuint v=compile(GL_VERTEX_SHADER,vs,"Guard vertex",0);
        GLuint f=compile(GL_FRAGMENT_SHADER,fs,"Guard fragment",0);
        if(!v || !f){if(v)g.DeleteShader(v);if(f)g.DeleteShader(f);return false;}
        GLuint q=g.CreateProgram();
        g.AttachShader(q,v);g.AttachShader(q,f);g.LinkProgram(q);
        g.DeleteShader(v);g.DeleteShader(f);
        GLint ok=0;
        g.GetProgramiv(q,GL_LINK_STATUS,&ok);
        if(!ok){g.DeleteProgram(q);return false;}
        program=q;
        view=g.GetUniformLocation(q,"rows");
        projection=g.GetUniformLocation(q,"projection");
        part=g.GetUniformLocation(q,"model");
        flow=g.GetUniformLocation(q,"state");
        air=g.GetUniformLocation(q,"air");
        std::vector<kit::Vertex> data;
        for(int lod=0;lod<3;++lod)for(int i=0;i<lamp_model::Parts;++i){
            if(lod && i>=lamp_model::Case){ranges[lod][i]=ranges[0][i];continue;}
            auto m=lamp_model::make(lamp_model::Part(i),lod);
            ranges[lod][i]={int(data.size()),int(m.i.size())};
            for(auto j:m.i)data.push_back(m.v[j]);
        }
        GLint saved=0;
        g.GetIntegerv(0x8894,&saved);
        g.GenVertexArrays(1,&vao);g.BindVertexArray(vao);
        g.GenBuffers(1,&buffer);g.BindBuffer(0x8892,buffer);
        g.BufferData(0x8892,ptrdiff_t(data.size()*sizeof(kit::Vertex)),data.data(),0x88e4);
        auto attribute=[](GLuint k,int size,GLenum type,int norm,size_t offset){
            g.EnableVertexAttribArray(k);
            g.VertexAttribPointer(k,size,type,GLboolean(norm),32,reinterpret_cast<void*>(offset));
        };
        attribute(0,3,0x1406,0,0);attribute(1,3,0x1400,1,12);attribute(2,2,0x1406,0,16);
        attribute(3,3,0x1401,1,24);attribute(4,3,0x1401,1,28);
        g.BindBuffer(0x8892,GLuint(saved));
        return true;
    }
    void piece(lamp_model::Part id,const kit::Mat& m,int lod=0){
        float state[]={float(id),time,still,strength};
        g.ProgramUniform4fv(program,flow,1,state);
        const float light[]={dim,dim<1.f?1.f:0.f,0,0};
        g.ProgramUniform4fv(program,air,1,light);
        const auto range=ranges[lod][id];
        const float rows[]={m.m[0][0],m.m[0][1],m.m[0][2],m.t.x,m.m[1][0],m.m[1][1],m.m[1][2],m.t.y,
                            m.m[2][0],m.m[2][1],m.m[2][2],m.t.z};
        g.ProgramUniform4fv(program,part,3,rows);
        g.DrawArraysInstanced(GL_TRIANGLES,range.first,range.count,1);
    }
    bool begin(const float* rows,const float* proj,float seconds,float rest,float power){
        if(!init())return false;
        time=seconds;still=rest;strength=power;
        g.BindVertexArray(vao);g.UseProgram(program);
        g.ProgramUniform4fv(program,view,3,rows);
        g.ProgramUniformMatrix4fv(program,projection,1,0,proj);
        return true;
    }
    void solid(const kit::Mat& m,int lod){
        piece(lamp_model::Iron,m,lod);
        piece(lamp_model::Fire,m,lod);
    }
};
