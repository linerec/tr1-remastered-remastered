// Light on the line between the lens and the first solid surface. No cone mesh.
// Laid over the picture when its sky and its haze are in it (post_pass): the fog before the sky holds the light as well.
    static const char* screen() { return R"GLSL(#version 430 core
out vec2 uv;
void main() {
    uv=vec2((gl_VertexID&1)*2,gl_VertexID&2);
    gl_Position=vec4(uv*2.-1.,-.99999,1.);
})GLSL"; }
    static const char* volume() { return R"GLSL(#version 430 core
layout(binding=28) uniform sampler2D sceneDepth;
layout(binding=27) uniform sampler2D fieldNoise;
layout(binding=26) uniform sampler2D was;
uniform vec4 rows[3],ship[4],air,glare[6],dye[6];
uniform mat4 proj;
in vec2 uv;
out vec4 frag;
// The integral of exp(-r*r) over a finite segment, in the ellipsoid's own axes.
// Approximate erf(x) by a rational sigmoid. The long lobes widen down the beam.
float erf1(float x) {
    x=clamp(x,-3.,3.);
    float a=x*(1.12838+x*x*(.2027+.0876*x*x));
    return a*inversesqrt(1.+a*a);
}
float integral(vec3 p,vec3 v,float limit,vec3 scale) {
    v*=scale; p*=scale;
    float k=inversesqrt(dot(v,v));
    v*=k;
    float t=-dot(v,p);
    vec3 side=p+v*t;
    return .88623*k*exp(-dot(side,side))*(erf1(limit/k-t)+erf1(t));
}
float scatter(vec3 p,vec3 v,float limit,float len,float veil) {
    // A softened inverse-square point source. Its antiderivative is atan(t/r)/r.
    float t=-dot(v,p);
    vec3 q=p+t*v;
    float r=sqrt(.16+dot(q,q));
    float along=(atan((limit-t)/r)+atan(t/r))/r;
    float halo=along*exp(-r*.135)*.146;
    float bloom=integral(p,v,limit,vec3(.104))*.013;
    v.y+=.115*v.z; p.y+=.115*p.z;
    float beam=integral(p-vec3(0,0,3),v,limit,vec3(2.3,2.3,.48))*.18
              +integral(p-vec3(0,0,9),v,limit,vec3(.91,.91,.18))*.057
              +integral(p-vec3(0,0,21),v,limit,vec3(.39,.39,.086))*.019
              +integral(p-vec3(0,0,41),v,limit,vec3(.20,.20,.05))*.004;
    return veil*(halo+bloom+beam*(.42+1.3*pow(max(0.,-v.z),8.)))*smoothstep(.05,2.,len);
}
void main() {
    float z=textureLod(sceneDepth,uv,0.).x*2.-1.;
    float vz=1./proj[2][3];
    vec2 xy=(uv*2.-1.-proj[2].xy*vz)/vec2(proj[0][0],proj[1][1]);
    vec3 ray=rows[0].xyz*xy.x+rows[1].xyz*xy.y+rows[2].xyz*vz;
    float limit=z>.999999?4000.:length(ray)*proj[3][2]/((z-proj[2][2]*vz)*434.);
    vec4 old=texelFetch(was,ivec2(gl_FragCoord.xy),0);
    vec3 eye=vec3(rows[0].w,rows[1].w,rows[2].w),look=normalize(ray),sum=vec3(0.);
    for(int i=0;i<6;++i) if(glare[i].w>0.) {
        vec3 a=glare[i].xyz-eye;
        float t=dot(a,look),r=length(t*look-a)/glare[i].w;
        if(t<.1 || r>1. || limit<t-.2) continue;
        sum+=dye[i].rgb*(exp(-r*5.7)*(1.-smoothstep(.65,1.,r))+4.*exp(-r*r*370.))*exp(-.31*t/max(1.,air.w));
    }
    mat3 local=transpose(mat3(ship[2].xyz,ship[3].xyz,ship[1].xyz));
    vec3 p=local*(eye-ship[0].xyz)-vec3(0,3.48,2.53),v=local*look;
    float d=length(p),t=clamp(-dot(p,v),0.,limit);
    vec3 m=p+t*v;
    if(ship[2].w>0. && dot(m,m)<3600.) {
        vec3 a=eye+look*min(t,max(1.,d-6.));
        vec2 drift=a.xy+vec2(.24,.61)*a.z+vec2(.32,-.09)*ship[3].w;
        float n=textureLod(fieldNoise,drift*.002,0.).x+textureLod(fieldNoise,drift*.00052,0.).y;
        float trans=exp(-d/max(48.,air.w*2.9))*ship[1].w*(.72+.28*n);
        vec3 delta=vec3(1.84,0,0);
        float amount=scatter(p+delta,v,limit,d,trans)+scatter(p-delta,v,limit,d,trans);
        sum+=vec3(1.,.987,.952)*(amount*.58*(1.-smoothstep(2500.,3600.,dot(m,m))));
    }
    if(dot(sum,sum)<1e-9) { frag=old; return; }
    // The finished picture holds encoded values. Light is added in linear ones and bends to white without an edge.
    vec3 c=mix(old.rgb/12.92,pow((old.rgb+.055)/1.055,vec3(2.4)),step(vec3(.04045),old.rgb));
    c=1.-(1.-c)*exp(-sum);
    c=mix(c*12.92,1.055*pow(max(c,vec3(1e-6)),vec3(1./2.4))-.055,step(vec3(.0031308),c));
    c+=(fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5)/255.;
    frag=vec4(c,dot(c,vec3(.299,.587,.114)));
})GLSL"; }
    GLuint link(const char* vertex,const char* pixel) {
        GLuint a=compile(GL_VERTEX_SHADER,vertex,"strip",0),b=compile(GL_FRAGMENT_SHADER,pixel,"strip",0);
        if(!a || !b) return 0;
        GLuint q=g.CreateProgram();
        g.AttachShader(q,a); g.AttachShader(q,b); g.LinkProgram(q);
        g.DeleteShader(a); g.DeleteShader(b);
        GLint ok=0; g.GetProgramiv(q,GL_LINK_STATUS,&ok);
        if(!ok) { g.DeleteProgram(q); return 0; }
        return q;
    }
    GLuint scatter=0,noise=0;
    void make_noise() {
        unsigned seed=4815;
        std::vector<unsigned char> pixels(512*512*4);
        for(auto& x:pixels) { seed=seed*1664525u+1013904223u; x=uint8_t(seed>>24); }
        GLint active=0,bound=0,unpack=0;
        g.GetIntegerv(0x84e0,&active); g.ActiveTexture(0x84c0+27);
        g.GetIntegerv(0x8069,&bound); g.GetIntegerv(0x88ef,&unpack);
        g.BindBuffer(0x88ec,0);
        g.GenTextures(1,&noise); g.BindTexture(0xde1,noise);
        g.TexImage2D(0xde1,0,0x8058,512,512,0,0x1908,0x1401,pixels.data());
        g.TexParameteri(0xde1,0x2801,g.GenerateMipmap?0x2703:0x2601); g.TexParameteri(0xde1,0x2800,0x2601);
        g.TexParameteri(0xde1,0x84fe,4);
        if(g.GenerateMipmap) g.GenerateMipmap(0xde1);
        g.BindBuffer(0x88ec,GLuint(unpack)); g.BindTexture(0xde1,GLuint(bound)); g.ActiveTexture(GLenum(active));
    }
