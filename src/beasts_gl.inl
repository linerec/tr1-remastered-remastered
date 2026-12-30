// Included in city_gl.cpp. One indexed batch, one skin per visitor.
namespace beasts {
namespace {
using M=filmmodel::M34;
struct Skin {
    M joint[51];
    float pos[4], effect[4], more[4];
};
static_assert(sizeof(Skin)==156*16);
struct Motion {
    std::vector<M> row;
    float fps=1;
};
struct Piece { unsigned first,count; };
struct Corner { float p[3]; uint32_t normal; float uv[2]; uint8_t tint[4], joints[4]; };
struct Wardrobe {
    GLuint buffers[5]{}, vao=0, weave=0, hide=0, show=0, shadow=0;
    Motion clip[kClips];
    Piece mesh[meshes]{};
    Skin skins[maxDraw];
    int count=0;
    float house[8]{};
    GLboolean paint[4]{};
    bool layered=false;
    int pool=-1;
    float trail[7][4]{};
} wardrobe;

const char* tailorVS=R"GLSL(
invariant gl_Position;
struct Skin { mat3x4 joint[51]; vec4 pos, effect, more; };
struct Corner { vec3 p; uint normal_; vec2 uv; uint tint; uint joints; };
layout(std430,binding=24) readonly buffer Skins { Skin body[]; };
layout(std430,binding=27) readonly buffer Cloth { Corner cloth[]; };
layout(location=0) in uint person_;
layout(location=10) uniform vec4 house[2];
#ifdef SHADOW
layout(location=12) uniform vec4 cast_;
#endif
void main() {
    Corner v=cloth[gl_VertexID];
    uvec4 b=uvec4(v.joints,v.joints>>8,v.joints>>16,v.joints>>24)&255u;
    vec4 root=body[person_].pos, e=body[person_].effect, a=body[person_].more;
    mat3x4 m=body[person_].joint[b.x];
    if (b.z!=0u) m+=(body[person_].joint[b.y]-m)*(float(b.z)/255.);
    vec3 p=vec4(v.p,1.)*m;
    uint mat=v.tint>>24;
    if (mat==12u && a.z<.15) p=vec3(0.);
    if (mat==4u && v.uv.y<0.) {
        p.y+=v.uv.y-.122*fract(v.uv.x+a.x*2.);
        p.x+=.007*sin(a.x*12.+v.uv.y*21.);
    } else if (mat==4u) p.y-=pow(fract(v.uv.x+a.x*v.uv.y),2.)*(v.p.y<.3?.22:.82);
    if (mat==6u && b.x==33u) {
        float r=fract(a.x*2.1+step(.11,length(p.xz-vec2(sign(p.x)*.31,0.)))*.5);
        vec2 centre=vec2(sign(p.x)*.31,0.);
        p.xz=mix(centre,p.xz,.42+r*.9);
        if (e.x>0. || e.y>0.) p.y=-1.;
    }
    if (e.x>0. && b.x!=32u && mat!=6u) {
        float k=e.x;
        if (b.x==5u) {
            p=mix(p,vec3(v.p.x-.38,v.p.y-1.684+.21*v.p.z,v.p.z+.26),k);
        } else {
            p.xz+=k*vec2(.14*sin(5.*v.p.y),.21*cos(3.5*v.p.y));
            float fold=.022+p.y*.063+.034*sin(26.*p.x+11.*p.z)+.075*p.z+.045*cos(21.*p.z);
            p.y=mix(p.y,max(.009,fold),k);
            if (mat==4u || mat==3u) p.y-=k*.22;
        }
    }
    if (e.y>0.) {
        p.z*=1.-e.y*.64;
        if (b.x==5u) p.x+=e.y*.32;
        p.y+=e.y*.21;
    }
    if (a.y>1.8) {
        p.y=max(.01,p.y);
        if (e.z>0. && mat==13u)
            p.x+=sign(v.p.x+.055)*e.z*.093*smoothstep(.6,1.1,v.p.y);
    }
    vec3 n=unpackSnorm4x8(v.normal_).xyz*mat3(m);
    vec2 f=vec2(sin(root.w),cos(root.w)), h=house[1].xy;
    mat2 yaw=mat2(f.y,-f.x,f.x,f.y), room=mat2(h,h.y,-h.x);
    n.xz=room*yaw*n.xz;
    p.xz=yaw*p.xz;
    p=p*a.y+root.xyz;
    p.xz=room*p.xz;
    vec3 rel=house[0].xyz-F.cam.xyz+434.*p;
#ifdef SHADOW
    if (cast_.w==0.) { gl_Position=clip_pos(rel); return; }
    vec3 c=rel-cast_.xyz;
    gl_Position=vec4(dot(c,F.light[0].xyz)/cast_.w,dot(c,F.light[1].xyz)/cast_.w,
        max(-1.,-dot(c,F.light[2].xyz)/F.light[0].w),1.);
#else
    v_rel=rel; v_n=n; v_uv=v.uv; v_tex=v.p;
    v_mat=mat; v_tint=v.tint; v_kind=5u; v_seed=0u;
    v_room=e; v_ao=1.; v_axis=a;
    // Pigment crosses the cuts and lip rolls continuously. v_tint is flat.
    if (mat==8u) {
        vec3 dye=rgb8(v.tint);
        v_uv=dye.rg;
        v_ao=dye.b;
    }
    gl_Position=clip_pos(rel);
#endif
}
)GLSL";
const char* tailorFS=R"GLSL(
layout(binding=57) uniform sampler2D tWool;
layout(binding=83) uniform sampler2D tSkin;
void main() {
    vec3 n=normalize(v_n), v=normalize(-v_rel);
    if (dot(v,n)<0.) n=-n;
    uint m=v_mat;
    vec4 w=texture(tWool,v_uv*vec2(3.,2.7));
    vec3 c=rgb8(v_tint);
    float rough=.31, metal=0.;
    if (m==8u) {
        vec2 uv=vec2(v_tex.z*.61+v_tex.y*.041,v_tex.x*.71+v_tex.y*.53);
        w=texture(tSkin,uv);
        c=vec3(v_uv,v_ao)*(vec3(.42+.86*w.b)-w.a*vec3(.036,.184,.157));
    }
    if (m==0u || m==7u || m==8u || m==13u) {
        vec3 t=cross(n,abs(n.y)>.94?vec3(0.,0.,1.):vec3(0.,1.,0.));
        n=normalize(n+(t*(w.r-.5)+cross(t,n)*(w.g-.5))*.91);
        if (m!=8u) c*=.53+w.b*.91;
        rough=m==7u?.52:m==8u?.158:.56-w.a*.43;
    }
    if (m==10u) { metal=.56; rough=.47; }
    if (m==2u) { metal=.54; rough=.24; }
    Surf s=Surf(c,n,rough,metal,1.,0.,vec3(0.),0.);
    vec3 lit=vec3(0.);
    vec3 world=F.cam.xyz+v_rel;
    int best=-1;
    for (int i=0;i<rooms_n.x;++i) {
        vec3 q=room_at(i,world);
        if (in_room(i,q)) { best=i; break; }
    }
    vec3 q;
    if (best<0) best=nearest_room(world,q);
    else q=room_at(best,world);
    if (best>=0) lit=indoors(best,q,s,v_rel,vec3(-1.));
    if (m==10u) lit*=.55+.7*max(0.,n.y);
    if (m==3u) lit*=.035;
    if (m==4u) lit+=vec3(.41,.46,.54);
    if (m==6u) lit+=vec3(.058,.071,.085);
    float rim=pow(max(0.,1.-abs(dot(n,v))),2.);
    if (m==0u || m==7u || m==1u || m==13u) {
        float bead=.006+.013*smoothstep(.28,.91,n.y);
        if (v_tex.y<.22 || v_tex.y>1.34) bead+=.012;
        float seam=textureLod(tWool,v_uv*vec2(.81,.86),.32).b;
        float fleck=textureLod(tWool,vec2(v_tex.x+v_tex.z,v_tex.y)*.94,.1).a;
        float facing=.46+.54*max(0.,n.y*.66+dot(n,v)*.58);
        lit*=facing*clamp(.02+1.81*seam,.34,1.46);
        if (m==0u) lit+=vec3(.095,.109,.13)*smoothstep(.79,1.,fleck)*(.18+rim+max(n.y,0.));
        lit+=vec3(.81,.91,1.)*bead*(rim+.24*max(n.y,0.))*(.53+w.a);
    }
    if (v_axis.y>1.8) {
        if (m==5u) lit=vec3(2.2,1.26,.32)*v_room.w;
        if (m==14u) lit*=.027;
        if (m==15u) lit*=vec3(.47,.61,.78);
        if (m==13u || m==14u) {
            vec3 d=v_tex-vec3(.037,1.105,.331);
            float r=length(d);
            float edge=m==14u?.18:.052+1.16*rim;
            lit+=v_room.w*edge*vec3(.64,.28,.069)*exp(-r*6.1);
        }
        if (m==0u || m==13u || m==1u || m==10u) {
            float wet=pow(max(0.,dot(reflect(-v,n),normalize(vec3(.63,.71,-.32)))),13.);
            lit*=m==10u?vec3(2.46,2.98,3.38):vec3(1.56,1.84,2.12);
            vec3 side=normalize(vec3(-.63,.47,.58));
            float nap=textureLod(tWool,v_uv*1.62,.51).b;
            float grazing=pow(max(0.,dot(n,side)),3.)*(.12+nap);
            lit+=vec3(.081,.074,.068)*grazing;
            lit+=vec3(.062,.058,.05)*(wet+.51*rim)*smoothstep(.18,.67,w.b);
        }
    }
    if (m==8u) {
        vec2 p=q.xz*12.+vec2(v_axis.x*.87,-v_axis.x*.34);
        p+=.44*sin(p.yx*2.18+v_axis.x);
        float net=pow(max(0.,1.-abs(sin(p.x+sin(p.y*1.7))+cos(p.y+sin(p.x*.68)))),9.);
        float shaft=exp(-.076*dot(q.xz-vec2(2.,-19.55),q.xz-vec2(2.,-19.55)));
        float dip=max(0.,v_axis.w-q.y);
        float ripples=.29+.71*smoothstep(.24,.79,w.b);
        if (best>=0) {
            vec3 scatter=room_knee(room_air(best,q,vec3(0.,1.,0.)));
            vec3 soft=vec3(.285,.332,.31)*scatter*c;
            lit+=soft*(.4+(1.-smoothstep(-.1,.05,n.y))*1.4);
            lit+=scatter*vec3(.23,.266,.265)*pow(rim,1.35)*ripples*smoothstep(.024,.18,v_uv.y);
        }
        lit*=vec3(.66,.651,.607)*exp(-dip*vec3(1.23,.78,.94));
        lit*=1.+(.55+shaft)*max(0.,n.y)*net*ripples*2.95+rim*ripples;
    }
    if (m==11u) lit*=.47;
    if (m==12u) lit*=.75;
    if (m==6u) lit*=.78;
    oColour=finish(lit,v_rel);
}
)GLSL";

M shift(V p) {
    M m;
    m.m[0][3]=p.x; m.m[1][3]=p.y; m.m[2][3]=p.z;
    return m;
}
M rotate(int axis,float a,V pivot={}) {
    M m;
    const int i=(axis+1)%3,j=(i+1)%3;
    m.m[i][i]=m.m[j][j]=cosf(a);
    m.m[i][j]=-sinf(a); m.m[j][i]=sinf(a);
    return shift(pivot)*m*shift(pivot*(-1));
}
M blend(const M& a,const M& b,float t) {
    M m;
    for (int i=0;i<3;++i) for (int j=0;j<4;++j) m.m[i][j]=a.m[i][j]+(b.m[i][j]-a.m[i][j])*t;
    return m;
}
struct Sample {
    const M *a,*b;
    float share;
    Sample(Clip act,float time) {
        const Motion& c=wardrobe.clip[act];
        const int n=int(c.row.size()/30);
        const bool loop=act==Walk || act==Stand || act==Loom || act==Stride;
        const float f=loop?fmodf(time*c.fps,float(n)):std::min(time*c.fps,float(n-1));
        const int i=std::clamp(int(f),0,n-1);
        a=c.row.data()+i*30; b=i+1<n?a+30:loop?c.row.data():a;
        share=f-i;
    }
    M operator[](int j) const { return blend(a[j],b[j],share); }
};
void suit(Skin& skin,const Pose& p) {
    M* const m=skin.joint;
    const Sample now(p.act,p.time), was(p.before,p.last);
    for (int j=0;j<30;++j) m[j]=p.blend<1?blend(was[j],now[j],p.blend):now[j];
    if (p.kind==Inspector) {
        // The shoulder follows the spine. Keep gravity on the lower cloth
        // when the spine turns down and let the free ends trail the walk.
        for (int j=0;j<16;++j) {
            const float a=(j%2?1.f:-1.f)*(.58f+float(j%8/2)*.654f+(j>=8?.065f:0.f));
            const float h=j>=8?1.52f:1.28f;
            const float at[]={.69f*sinf(a),h,.48f*cosf(a)};
            float q[3];
            m[3].apply(at,q);
            const float yaw=atan2f(m[3].m[0][2],m[3].m[2][2]);
            M drape=rotate(1,yaw)*rotate(0,p.lag[j]);
            drape.m[1][1]*=std::clamp((q[1]-.045f)/(h-(j>=8?.86f:.23f)),.14f,1.f);
            drape=shift(read(q))*drape*shift(read(at)*(-1));
            m[35+j]=blend(m[3],drape,.82f);
        }
        // The tongs angle out across the platform, clear of the tails.
        m[17]=m[17]*rotate(1,.47f,{-.674f,.58f,.254f});
        m[34]=m[17]*rotate(0,-p.opening*.062f,{-.674f,.58f,.544f});
        return;
    }
    for (int i=0;i<2;++i) {
        const int arm=8+8*i;
        m[30+i]=m[0]*rotate(0,p.hem[i],up(.913f));
        const M swing=rotate(0,p.cuff[i],up(1.14f));
        m[arm]=m[arm]*swing;
        m[arm+1]=m[arm+1]*swing;
    }
    const float t=p.roll;
    m[32]=shift({t*.96f,t>0?.022f+fabsf(sinf(t*17))*.38f*(1-t)*(1-t):-2.f,.18f+t*.48f})
          *rotate(0,1.57f*ease(6*t-5))*rotate(2,-45*t);
}
void dress(Skin& skin,const Pose& p) {
    skin.pos[0]=p.p.x; skin.pos[1]=p.p.y; skin.pos[2]=p.p.z; skin.pos[3]=p.yaw;
    skin.effect[0]=p.folded; skin.effect[1]=p.hung; skin.effect[2]=p.gape; skin.effect[3]=p.glow;
    skin.joint[33]=M{};
    skin.more[0]=p.age; skin.more[1]=1; skin.more[2]=p.opening; skin.more[3]=p.phase;
    if (p.extra==Hole || p.extra==Folded) { skin.joint[0]=M{}; return; }
    if (p.extra==Tokens) {
        suit(skin,p);
        skin.more[1]=1.9f;
        skin.joint[1]=skin.joint[17]*shift({-.394f,-.19f,.372f});
        skin.joint[0]=skin.joint[9]*shift({.674f,-.31f,-.016f});
        return;
    }
    if (p.kind==Inspector) skin.more[1]=1.9f;
    if (p.kind==Fish) {
        skin.pos[3]=0;
        for (int i=0;i<24;++i) {
            const V d=unit(p.spine[std::max(i-1,0)]-p.spine[std::min(i+1,23)]);
            const M yaw=rotate(1,atan2f(d.x,d.z));
            const M axis=yaw*rotate(0,-asinf(std::clamp(d.y,-1.f,1.f)));
            skin.joint[i]=shift(p.spine[i]-p.p)*axis*shift({0,0,i/3.f});
            const float depth=.169f*ease(i*.21f)+.118f*ease((i-11)/11.f);
            skin.joint[i].m[1][3]-=depth;
        }
        skin.more[3]=p.level;
        skin.joint[24]=skin.joint[0]*rotate(0,p.opening*.52f,{0,-.082f,-.39f});
        return;
    }
    if (p.kind==Brolly) {
        const float k=1-p.opening;
        const M tilt=rotate(0,p.pitch);
        for (int j=0;j<8;++j) {
            const float a=j*pi*.25f;
            M rib;
            rib.m[2][2]=1-.91f*k;
            rib.m[1][2]=-.59f*k;
            M brace=rib;
            brace.m[1][3]=-.31f*k;
            brace.m[1][2]+=.31f*k/.37f;
            const M axis=tilt*rotate(1,a);
            skin.joint[j]=axis*rib*rotate(1,-a);
            M claw;
            claw.m[2][2]=1-.92f*k;
            claw.m[1][1]=1-.77f*k;
            claw.m[1][3]=-.68f*k;
            skin.joint[18+j]=axis*claw*rotate(1,-a);
            skin.joint[8+j]=axis*brace*rotate(1,-a);
        }
        skin.joint[16]=tilt;
        skin.joint[17]=tilt*shift(up(-.31f*k));
        return;
    }
    if (p.kind==Rat) {
        skin.more[1]=p.opening;
        skin.pos[1]+=p.pitch;
        M* m=skin.joint;
        for (int i=0;i<3;++i) m[i]=rotate(1,.16f*sinf(p.phase-i*.82f),{0,0,.03f-i*.042f});
        for (int i=0;i<3;++i)
            m[i+3]=m[i+2]*rotate(1,.31f*sinf(.55f*p.phase-i*.95f),{0,0,-.097f-i*.074f});
        const float gather=.014f*sinf(p.phase*2);
        m[0]=shift({0,p.sniff*.022f,gather})*m[0]*rotate(0,-p.sniff*.33f,{0,.04f,.048f});
        m[2]=shift({0,-gather*.31f,-gather})*m[2];
        for (int i=3;i<6;++i) m[i]=shift({0,0,-gather})*m[i];
        for (int i=0;i<4;++i) {
            const float a=p.phase+(i==0 || i==3?0:pi);
            m[6+i]=shift(up(.011f*std::max(0.f,cosf(a))))*
                rotate(0,.81f*sinf(a),{0,.049f,i<2?.04f:-.062f});
        }
        if (p.roll>0) {
            const M roll=rotate(2,2*pi*ease(p.roll),{0,.062f,0});
            for (int i=0;i<10;++i) m[i]=roll*m[i];
        }
        return;
    }
    suit(skin,p);
}
bool loadCloth(FILE* file) {
    auto& w=wardrobe;
    const auto get=[&](void* dst,size_t bytes) { return fread(dst,1,bytes,file)==bytes; };
    struct Header { char tag[8]; unsigned nv,ni,nc,side; } hdr;
    if (!get(&hdr,sizeof hdr) || memcmp(hdr.tag,"TRBEAS04",8) || hdr.nv>250000 || hdr.ni>1200000 ||
        hdr.nc!=kClips || (hdr.side!=512 && hdr.side!=256) || !get(w.mesh,sizeof w.mesh)) return false;
    std::vector<Corner> v(hdr.nv);
    std::vector<uint32_t> i(hdr.ni), wool(hdr.side*hdr.side);
    if (!get(v.data(),v.size()*sizeof(Corner)) || !get(i.data(),i.size()*4) || !get(wool.data(),wool.size()*4)) return false;
    std::vector<uint32_t> hide(wool.size());
    if (!get(hide.data(),hide.size()*4)) return false;
    for (auto& m:w.mesh) if (m.first>hdr.ni || m.count>hdr.ni-m.first) return false;
    for (auto& a:v) if (a.joints[0]>=51 || a.joints[1]>=51) return false;
    for (auto a:i) if (a>=hdr.nv) return false;
    for (auto& c:w.clip) {
        unsigned n;
        if (!get(&n,4) || !n || n>1024 || !get(&c.fps,4) || !(c.fps>0 && c.fps<200)) return false;
        c.row.resize(n*30);
        if (!get(c.row.data(),c.row.size()*sizeof(M))) return false;
    }
    unsigned ids[maxDraw];
    for (int j=0;j<maxDraw;++j) ids[j]=j;
    w.buffers[0]=buffer(v.data(),v.size()*sizeof(Corner));
    w.buffers[1]=buffer(i.data(),i.size()*4);
    w.buffers[2]=buffer(ids,sizeof ids);
    w.buffers[3]=buffer(nullptr,sizeof w.skins,DYNAMIC);
    w.buffers[4]=buffer(nullptr,meshes*sizeof(Cmd),DYNAMIC);
    gl.CreateVertexArrays(1,&w.vao);
    gl.VertexArrayElementBuffer(w.vao,w.buffers[1]);
    gl.VertexArrayVertexBuffer(w.vao,0,w.buffers[2],0,4);
    gl.EnableVertexArrayAttrib(w.vao,0);
    gl.VertexArrayAttribIFormat(w.vao,0,1,U32,0);
    gl.VertexArrayBindingDivisor(w.vao,0,1);
    gl.CreateTextures(TEX2D,1,&w.weave);
    gl.TextureStorage2D(w.weave,hdr.side==512?10:9,0x8058,hdr.side,hdr.side);
    gl.TextureSubImage2D(w.weave,0,0,0,hdr.side,hdr.side,0x1908,0x1401,wool.data());
    gl.GenerateTextureMipmap(w.weave);
    gl.CreateTextures(TEX2D,1,&w.hide);
    gl.TextureStorage2D(w.hide,hdr.side==512?10:9,0x8058,hdr.side,hdr.side);
    gl.TextureSubImage2D(w.hide,0,0,0,hdr.side,hdr.side,0x1908,0x1401,hide.data());
    gl.GenerateTextureMipmap(w.hide);
    using namespace glsl;
    program(w.show,{shader(0x8B31,{head,kOut.c_str(),tailorVS},"coat"),
                    shader(0x8B30,{head,kIn.c_str(),surface,tailorFS},"wool")},"coats");
    program(w.shadow,{shader(0x8B31,{head,kOut.c_str(),"#define SHADOW\n",tailorVS},"coat depth"),
                      shader(0x8B30,{"#version 450 core\nvoid main() {}"},"coat depth")},"coat shadows");
    return made.settle({&w.show,&w.shadow});
}
void openCloth(const wchar_t* folder) {
    FILE* f=nullptr;
    if (!_wfopen_s(&f,(std::wstring(folder)+L"\\beasts.trp").c_str(),L"rb")) {
        if (!loadCloth(f)) { wardrobe.show=0; log("beasts: failed to load"); }
        fclose(f);
    }
}
void closeCloth() {
    auto& w=wardrobe;
    if (!w.vao) return;
    gl.DeleteVertexArrays(1,&w.vao);
    gl.DeleteBuffers(5,w.buffers);
    gl.DeleteTextures(1,&w.weave);
    gl.DeleteTextures(1,&w.hide);
    w.vao=w.show=w.shadow=0;
    w.count=0;
}
#ifdef BEAST_VIEW
struct Timing {
    GLuint q[16]{};
    int slot=0;
    double cpu=0;
    std::chrono::steady_clock::time_point start;
    void begin() { start=std::chrono::steady_clock::now(); }
    void end() { cpu+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count(); }
} timing;
#endif
void fit(const GLint* paint) {
#ifdef BEAST_VIEW
    timing.cpu=0;
    timing.begin();
#endif
    auto& w=wardrobe;
    w.count=0;
    w.pool=-1;
    if (!w.show || of_whom!=two) return;
    Picture f;
    picture(f);
    if (!f.count) return;
    const auto* house=roomgl::house(f.room);
    if (!house) return;
    for (int i=0;i<f.count;++i) if (f.pose[i].kind==Fish) {
        const auto& p=f.pose[i];
        w.pool=f.room;
        for (int j=0;j<7;++j) {
            const auto& q=p.spine[j?j*3:0];
            auto& a=w.trail[j];
            a[0]=q.x; a[1]=q.z; a[2]=sat(1-(p.level-q.y-.19f)*2.8f);
            a[3]=p.age;
        }
    }
    w.layered=false;
    for (int i=0;i<4;++i) w.paint[i]=GLboolean(paint[i]);
    memcpy(w.house,house->o,12);
    memcpy(w.house+4,house->along,8);
    Cmd cmd[meshes]{};
    unsigned n=0;
    for (int k=0;k<meshes;++k) {
        unsigned start=n;
        for (int i=0;i<f.count;++i) if ((f.pose[i].extra?f.pose[i].extra:int(f.pose[i].kind))==k) dress(w.skins[n++],f.pose[i]);
        if (k==Inspector && start!=n) w.layered=true;
        if (start!=n) cmd[w.count++]={w.mesh[k].count,n-start,w.mesh[k].first,0,start};
    }
    gl.NamedBufferSubData(w.buffers[3],0,n*sizeof(Skin),w.skins);
    gl.NamedBufferSubData(w.buffers[4],0,w.count*sizeof(Cmd),cmd);
#ifdef BEAST_VIEW
    timing.end();
#endif
}
void batch(const float* cast) {
    auto& w=wardrobe;
    if (!w.count || of_whom!=two) return;
#ifdef BEAST_VIEW
    if (!timing.q[0]) gl.GenQueries(16,timing.q);
    const int q=timing.slot%8*2;
    if (!cast) gl.QueryCounter(timing.q[q],0x8E28);
    timing.begin();
#endif
    const GLuint p=cast?w.shadow:w.show;
    gl.UseProgram(p);
    gl.ProgramUniform4fv(p,10,2,w.house);
    if (cast) gl.ProgramUniform4fv(p,12,1,cast);
    else { gl.BindTextureUnit(57,w.weave); gl.BindTextureUnit(83,w.hide); }
    gl.BindBufferBase(SSBO,24,w.buffers[3]);
    gl.BindBufferBase(SSBO,27,w.buffers[0]);
    gl.BindVertexArray(w.vao);
    gl.BindBuffer(INDIRECT,w.buffers[4]);
    gl.Disable(CULL);
    if (!cast && w.layered) {
        // The nested greatcoats cover each other many times from behind.
        const float camera[4]={};
        gl.UseProgram(w.shadow);
        gl.ProgramUniform4fv(w.shadow,10,2,w.house);
        gl.ProgramUniform4fv(w.shadow,12,1,camera);
        gl.ColorMask(0,0,0,0);
        gl.MultiDrawElementsIndirect(TRIS,U32,nullptr,w.count,sizeof(Cmd));
        gl.ColorMask(w.paint[0],w.paint[1],w.paint[2],w.paint[3]);
        gl.UseProgram(p);
    }
    gl.MultiDrawElementsIndirect(TRIS,U32,nullptr,w.count,sizeof(Cmd));
    gl.Enable(CULL);
#ifdef BEAST_VIEW
    timing.end();
    if (!cast) {
        gl.QueryCounter(timing.q[q+1],0x8E28);
        const int old=(q+8)%16;
        if (++timing.slot>4) {
            GLuint64 a=0,b=0;
            gl.GetQueryObjectui64v(timing.q[old],0x8866,&a);
            gl.GetQueryObjectui64v(timing.q[old+1],0x8866,&b);
            printf("beasts %d cpu %.5f gpu %.5f\n",timing.slot,timing.cpu,double(b-a)*1.e-6);
        }
    }
#endif
}
}
const float* bowWave(int room) {
    return room==wardrobe.pool ? wardrobe.trail[0] : nullptr;
}
void draw() { batch(nullptr); }
}
