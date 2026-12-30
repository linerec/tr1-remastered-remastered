// Drawn over the sea. Coordinates on the water use the same displacement
// cascades as home_ocean. Each strip fades to zero before its last vertex.
const char* surfVertex=R"GLSL(#version 450 core
layout(location=0) uniform vec4 frame[16];
layout(location=16) uniform int layer;
layout(location=17) uniform vec4 trail[176];
layout(binding=42) uniform sampler2DArray waves;
layout(binding=43) uniform sampler2D basin;
out vec4 uv;
out vec3 pos;
out float lit;
const vec2 corners[6]=vec2[6](vec2(0),vec2(1,0),vec2(1),vec2(0),vec2(1),vec2(0,1));
vec2 grid(int w,int h){
    int k=gl_VertexID/6;
    return (vec2(k%w,k/w)+corners[gl_VertexID%6])/vec2(w,h);
}
vec3 water(vec2 p){
    if(frame[15].x<.5) return vec3(p.x,frame[15].y,p.y);
    vec2 q=p-vec2(184320.,-499712.)/434.;
    vec2 mk=textureLod(basin,q*frame[14].xy+frame[14].zw,0.).gb;
    float low=.82*(1.-smoothstep(.4,7.,32.*mk.x));
    vec3 d=textureLod(waves,vec3(q/420.,0.),0.).xyz*(1.-low)
          +textureLod(waves,vec3(q/67.,1.),0.).xyz*(1.-.8*low)
          +textureLod(waves,vec3(q/11.,2.),1.).xyz*(1.-.55*low);
    return vec3(p.x,0.,p.y)+d*(1.-.86*mk.y);
}
vec4 rnd(uint i){
    uvec4 n=uvec4(i)*uvec4(1271,313,71,17)+uvec4(5,1,9,3);
    n=(n^(n>>16u))*0x7feb352du;
    n=(n^(n>>15u))*0x846ca68bu;
    return vec4(n^(n>>16u))*(1./4294967296.);
}
void main(){
    vec3 eye=vec3(frame[0].w,frame[1].w,frame[2].w);
    vec2 f=frame[12].xy,r=vec2(f.y,-f.x),centre=frame[7].xz;
    float speed=frame[12].z,t=frame[8].w;
    lit=.16+.84*(1.-frame[7].w);
    if(layer==0){
        vec2 a=(grid(22,44)-.5)*vec2(5.,10.);
        pos=water(centre+a.x*r+a.y*f);
        vec3 p=pos-frame[7].xyz;
        uv=vec4(dot(p,frame[8].xyz),dot(p,frame[10].xyz),dot(p,frame[9].xyz),speed);
        pos.y+=.026;
    }else if(layer==1){
        vec2 a=grid(16,3);
        int k=2*gl_InstanceID;
        vec4 q=mix(trail[k],trail[k+2],a.y);
        vec4 b=mix(trail[k+1],trail[k+3],a.y);
        float w=(a.x*2.-1.)*(1.89+b.x*.21);
        pos=water(q.xy+q.zw*w);
        pos.y+=.041;
        uv=vec4(w,b.x,b.y,b.z);
    }else{
        bool drops=layer==3;
        float side=(gl_InstanceID&1)==0?-1.:1.;
        float force=frame[13].w;
        float heel=clamp(side*frame[12].w*1.8,-.55,.55);
        vec4 seed=rnd(uint(gl_InstanceID));
        vec2 q=grid(56,9);
        float a=q.x,b=q.y;
        if(drops){
            a=fract(seed.x+t*(1.58+.94*seed.z));
            b=.04+1.01*seed.y;
        }
        // The sheet leaves the chine almost flat, curls up and spreads.
        // Its envelope peaks a third of the way down then runs out astern.
        float arch=6.75*a*(1.-a)*(1.-a);
        float z=2.52-a*(7.4+force*2.15);
        float x=.44+.52*smoothstep(0.,.23,a)+a*a*(.45+1.94*force);
        float reach=.17+(.41+.86*a+.54*arch)*force;
        float h=arch*(.16+1.45*force)*(1.+.46*heel);
        float lift=b*(1.49-.53*b);
        x+=reach*b*(.47+.53*b);
        if(drops){
            x+=arch*(seed.z-.26)*.81;
            lift*=.35+1.04*seed.w;
        }
        vec2 at=centre+f*z+r*(x*side);
        float base=frame[15].y;
        if(!drops) base=mix(water(at).y,base,smoothstep(0.,.54,b));
        pos=vec3(at.x,base+.035+h*lift,at.y);
        float opacity=(.35+.65*force)*smoothstep(1.,4.,speed)*(1.+.48*heel);
        // At tangency both sides of the curl project into the same pixels.
        // Fade across that fold using the continuous sheet normal.
        if(!drops){
            vec3 across=vec3(side*r.x,0.,side*r.y)*reach*(.47+1.06*b);
            across.y=h*(1.49-1.06*b);
            vec3 along=vec3(-f.x,0.,-f.y);
            float facing=abs(dot(normalize(cross(along,across)),normalize(eye-pos)));
            opacity*=mix(.13,1.,smoothstep(.018,.32,facing));
        }
        uv=vec4(a,b,opacity,side);
        if(drops){
            vec2 c=corners[gl_VertexID%6]*2.-1.;
            bool mist=seed.z>.936;
            float radius=mix(.003,.013,pow(fract(53.*seed.x),3.))*(.47+.53*force);
            if(mist) radius=.045+.104*seed.w;
            pos+=radius*(c.x*frame[0].xyz+c.y*frame[1].xyz)*vec3(1.,-1.,1.);
            uv=vec4(c,opacity*arch*(mist?.24:1.15),mist?1.:0.);
        }
        lit*=1.+1.7*pow(max(dot(normalize(pos-eye),frame[13].xyz),0.),3.);
    }
    vec3 d=(pos-eye)*vec3(434.,-434.,434.);
    gl_Position=mat4(frame[3],frame[4],frame[5],frame[6])*vec4(dot(frame[0].xyz,d),dot(frame[1].xyz,d),dot(frame[2].xyz,d),1.);
}
)GLSL";
const char* surfFragment=R"GLSL(#version 450 core
layout(location=0) uniform vec4 frame[16];
layout(location=16) uniform int layer;
layout(binding=41) uniform sampler2D froth;
in vec4 uv;
in vec3 pos;
in float lit;
out vec4 colour;
void main(){
    float t=frame[8].w;
    vec3 white=mix(vec3(.83,.95,1.04)*lit,vec3(.02,.42,.92),.92*frame[15].z);        // on a night of the sea sparkle all she stirs is blue light
    if(layer==3){
        float k=max(0.,1.-dot(uv.xy,uv.xy));
        colour=vec4(white*1.37,uv.z*k*mix(1.,k*k,uv.w));
        return;
    }
    if(layer==2){
        vec2 p=vec2(uv.x*1.67-t*.94,uv.y*.49+uv.w*.28);
        vec4 n=texture(froth,p);
        vec4 m=texture(froth,p*vec2(1.76,2.8)+vec2(-t*.58,.09*n.r));
        float a=smoothstep(0.,.095,uv.x)*(1.-smoothstep(.48,1.,uv.x));
        float b=uv.y+.32*(n.r-.5)+.16*(m.g-.5);
        float tear=1.-smoothstep(.12,.91,b);
        float holes=smoothstep(.31,.77,.51*m.r+.49*n.g+.19-.31*b);
        colour=vec4(white*(.78+.52*m.b),a*uv.z*tear*(1.-smoothstep(.77,1.,uv.y))*(.12+.88*holes)*smoothstep(0.,.13,uv.y));
        return;
    }
    vec2 p=pos.xz*.152;
    vec4 n=texture(froth,p+vec2(.024,-.031)*t);
    vec4 m=texture(froth,3.47*p+.072*n.rg+vec2(.061,.018)*t);
    float turbulent=n.r-.5+.56*(m.r-.5);
    float bubbles=smoothstep(.25,.78,.46*n.g+.32*m.g+.22*m.b);
    if(layer==1){
        float d=uv.y;
        float a=abs(uv.x+turbulent*(.39+.041*d));
        float ridge=1.01+.133*d;
        float side=1.-smoothstep(.025,.39+.038*d,abs(a-ridge));
        float screw=1.-smoothstep(.11,.86+.076*d,a);
        float churn=side*1.14+screw*(.89-.014*d)+.12*(1.-smoothstep(.7*ridge,ridge,a));
        float fade=(1.-smoothstep(3.,40.,d))*smoothstep(0.,.62,d)*(1.-smoothstep(1.55+.21*d,1.87+.21*d,abs(uv.x)));
        float broken=smoothstep(.08,.72,bubbles+.45*turbulent+.1-d*.009);
        colour=vec4(white*(.67+.54*m.g),clamp(churn*fade*uv.z*(.22+broken),0.,.96));
        return;
    }
    // Keel and flare at this height, in the rolling hull's own axes.
    float z=uv.y;
    float width=1.04-.017*pow(max(-z,0.),2.)*.55-.127*pow(max(z-1.,0.),2.);
    float keel=-.44+.17*pow(max(0.,z-1.94),2.);
    float beam=max(.02,width)*mix(.05,1.,smoothstep(keel-.035,keel+.31,uv.z));
    float edge=max(abs(uv.x)-beam,max(-3.7-z,z-3.42));
    float q=edge+.089*turbulent;
    float shade=(1.-smoothstep(-.12,.91,q))*.55*(1.-smoothstep(.4,2.1,-uv.z));
    float reflection=(1.-smoothstep(-.06,.55,q+.29*turbulent))*.57;
    vec3 under=mix(vec3(.004,.022,.027),vec3(.31,.048,.012)*(.54+m.g)*lit,reflection);
    float pace=smoothstep(0.,16.,uv.w);
    float bow=smoothstep(.75,2.9,z)*smoothstep(1.,6.,uv.w);
    float w=.088+.18*pace+.41*bow;
    float touch=smoothstep(keel-.045,keel+.07,uv.z);
    float foam=(1.-smoothstep(.004,w,abs(q+turbulent*w*.72)))*touch;
    foam*=clamp((.54+.46*pace+1.24*bow)*(.31+1.3*bubbles),0.,1.);
    colour=vec4(mix(under,white,foam),max(shade,foam)*(1.-smoothstep(4.36,4.9,abs(z))));
}
)GLSL";

// A periodic noise tile. Red carries the large eddies, green the torn
// smaller bubbles, blue the flecks. Let the sampler filter them in distance.
unsigned noiseTile=0,waterProgram=0,waterArray=0;
using Indexed=void(__stdcall*)(unsigned,unsigned,int*);
Indexed binding=nullptr;
void createTile(){
    std::vector<unsigned char> tile(512*512*4);
    auto noise=[](int x,int y,int n) {
        auto sample=[&](int i,int j) {
            uint32_t a=(i&(n-1))+n*((j&(n-1))+n*7817u);
            a=(a^(a>>16))*0x7feb352du; a=(a^(a>>15))*0x846ca68bu;
            return float(a>>8)/16777216;
        };
        float u=x*(n/512.f),v=y*(n/512.f);
        int i=int(u),j=int(v);
        u-=i; v-=j; u*=u*(3-2*u); v*=v*(3-2*v);
        return ((1-u)*sample(i,j)+u*sample(i+1,j))*(1-v)+((1-u)*sample(i,j+1)+u*sample(i+1,j+1))*v;
    };
    for(int j=0;j<512;++j) for(int i=0;i<512;++i) {
        auto p=tile.data()+4*(512*j+i);
        auto pack=[](float a){return static_cast<unsigned char>(255*clamp((a-.5f)*1.55f+.5f));};
        float a=noise(i,j,8),b=noise(i,j,16),c=noise(i,j,32),d=noise(i,j,64),e=noise(i,j,128),f=noise(i,j,256);
        p[0]=pack(.44f*a+.25f*b+.16f*c+.09f*d+.06f*e);
        p[1]=pack(.29f*c+.24f*d+.26f*e+.21f*f);
        p[2]=pack(.45f*f+.55f*noise(i,j,512));
        p[3]=255;
    }
    gl.CreateTextures(city::TEX2D,1,&noiseTile);
    gl.TextureStorage2D(noiseTile,10,0x8058,512,512);
    gl.TextureSubImage2D(noiseTile,0,0,0,512,512,0x1908,0x1401,tile.data());
    gl.GenerateTextureMipmap(noiseTile);
    gl.TextureParameteri(noiseTile,0x2801,0x2701);
    gl.TextureParameteri(noiseTile,0x2800,0x2601);
    auto dll=GetModuleHandleW(L"opengl32.dll");
    if(dll) {
        auto loader=GetProcAddress(dll,"wglGetProcAddress");
        PROC (WINAPI *lookup)(LPCSTR)=nullptr;
        std::memcpy(&lookup,&loader,sizeof lookup);
        if(lookup) {
            auto fn=lookup("glGetIntegeri_v");
            std::memcpy(&binding,&fn,sizeof fn);
        }
    }
}
void surface(const Hull& s,const Trail& track,float b[][4]) {
    gl.UseProgram(waterProgram); gl.BindVertexArray(waterArray);
    // Home leaves its FFT and calm mask on 27 and 29 after the sea pass.
    // Read them only, with dedicated sampler bindings for the boat.
    int waves=0,maskId=0;
    if(binding && oceanBounds(b[14])) {
        binding(0x8C1D,27,&waves);
        binding(0x8069,29,&maskId);
    }
    b[15][0]=waves && maskId ? 1.f:0.f;
    b[15][1]=s.flying?0:s.y-.15f*s.plane; b[15][2]=seaglow::now();
    gl.BindTextureUnit(42,waves); gl.BindTextureUnit(43,maskId);
    gl.BindSampler(42,0); gl.BindSampler(43,0);
    gl.ProgramUniform4fv(waterProgram,0,16,b[0]);
    gl.DepthMask(0);
    auto batch=[](int layer,int vertices,int count) {
        gl.ProgramUniform1i(waterProgram,16,layer);
        gl.DrawArraysInstanced(city::TRIS,0,vertices,count);
    };
    batch(0,22*44*6,1);
    float rows[88][8];
    int count=0;
    float distance=0;
    for(int i=0;i<=track.count && count<88;++i) {
        Trail::Sample a=i?track.path[(track.head+376-i)%376]:
            Trail::Sample{s.x,s.z,s.yaw,s.speed,s.turn,s.flying?0:clamp(s.speed/10)};
        float x=sinf(a.yaw),z=cosf(a.yaw);
        float u=a.x-3.38f*x,v=a.z-3.38f*z;
        if(count) {
            float d=std::hypot(u-rows[count-1][0],v-rows[count-1][1]);
            if(d<.07f) continue;
            if(d>4 || distance>=40) break;
            distance+=d;
        }
        auto& q=rows[count++];
        q[0]=u; q[1]=v; q[2]=z; q[3]=-x; q[4]=distance;
        q[5]=a.foam*clamp(1-i/190.f); q[6]=a.turn; q[7]=0;
        if(i>=190) break;
    }
    if(count>1) {
        rows[count-1][5]=0;
        gl.ProgramUniform4fv(waterProgram,17,2*count,rows[0]);
        batch(1,16*3*6,count-1);
    }
    if(!s.flying && s.speed>1) {
        batch(2,56*9*6,2);
        batch(3,6,2*int(360+1900*b[13][3]));
    }
}
