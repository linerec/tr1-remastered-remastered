#pragma once
namespace trmod { namespace city { namespace glsl {
const char* const chips_vs=R"GLSL(
layout(location=0) uniform vec4 chip[192];
layout(binding=50) uniform sampler3D tSky;
layout(binding=51) uniform sampler2DArrayShadow sunMap;
layout(std430,binding=18) readonly buffer Lamps { vec4 lamp[]; };
layout(std430,binding=19) readonly buffer Lit { uint lit[]; };
flat out vec4 phase;
out vec3 pos;
float skyOpen(vec3 p) {
    float y = max(p.y,0.);
    vec4 a = F.level[0], b = vec4(a.yzw,F.level[1].x);          // which of the eight layers, and how far to the next
    vec3 c = F.level[1].xyz, d = F.level[1].yzw;
    float k = dot(clamp((y-a)/(b-a),0.,1.),vec4(1.))+dot(clamp((y-c)/(d-c),0.,1.),vec3(1.));
    vec3 s = vec3(textureSize(tSky,0));
    return textureLod(tSky,vec3(p.xz/(2.*S)/s.xy,(k+.5)/s.z),0.).r*(1.-F.light[1].w);
}
vec3 fieldLight(vec3 p) {
    vec3 q=p-F.cam.xyz-F.casc[0].xyz;
    float sun=F.sun.w*(1.-.7*grey());
    if(sun>.01 && F.casc[0].w>0.) {
        vec2 u=vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/F.casc[0].w;
        float z=.5-(.5*dot(q,F.light[2].xyz)+5.)/F.light[0].w;
        if(max(abs(u.x),abs(u.y))<.98) sun*=textureLod(sunMap,vec4(.5+.5*u,0.,z),0.);
    }
    vec3 c=mix(vec3(.18,.205,.25),vec3(.01,.016,.032),F.hour.x)*(.42+.85*skyOpen(p));
    c+=sun*mix(vec3(.83,.76,.63),vec3(1.,.51,.22),F.hour.y);
    if(lit_up()>.01) {
        ivec2 g=clamp(ivec2(p.xz/(8.*S)),ivec2(0),ivec2(63));
        int at=(g.x*64+g.y)*24;
        for(int i=1;i<=int(lit[at]);++i) {
            uint id=lit[at+i];
            vec4 a=lamp[id*2u], b=lamp[id*2u+1u];
            vec3 d=a.xyz-p;
            float r=dot(d,d), f=max(0.,1.-r/(a.w*a.w+1.));
            c+=lit_up()*lamp_colour(b.rgb,a.xyz,b.w,id)*abs(b.w)*f*f/(1.+r/550000.);
        }
    }
    return c+.34*shot_light(p,vec3(0,1,0));
}
out vec2 uv;
flat out vec4 dye;
flat out int kind;
void main() {
    // Service pistol. Six faces of each piece, in the right hand's frame.
    if(chip[0].w==7.) {
        int face=gl_InstanceID%6, part=gl_InstanceID/6, k=face/2;
        vec3 d=normalize(chip[1].xyz), r=normalize(vec3(d.z,0,-d.x));
        mat3 rot=mat3(r,cross(d,r),d);
        vec3 halfSize[5]=vec3[5](vec3(7,8,41),vec3(7,21,10),vec3(5,4,22),vec3(2,2,3),vec3(5,5,2));
        vec3 centre[5]=vec3[5](vec3(0,15,20),vec3(0,-11,0),vec3(0,4,29),vec3(0,24,52),vec3(0,15,62));
        vec3 n=vec3(0), s;
        n[k]=(face%2==0)?-1.:1.;
        s=n; s[(k+1)%3]=float(gl_VertexID&1)*2.-1.; s[(k+2)%3]=float(gl_VertexID>>1)*2.-1.;
        vec3 p=centre[part]+s*halfSize[part];
        if(part==1) p.z+=.24*p.y;
        gl_Position=clip_pos(chip[0].xyz-F.cam.xyz+rot*p);
        kind=7; uv=vec2(0);
        float light=.24+.8*max(0.,dot(rot*n,vec3(.5,.8,-.3)));
        dye=vec4(vec3(.14,.162,.19)*light*(part==4?.1:part==1?.4:1.),1.);
        return;
    }
    int i=4*gl_InstanceID;
    vec4 a=chip[i], b=chip[i+1];
    kind=int(a.w); dye=chip[i+2];
    phase=chip[i+3];
    vec3 R=F.row[0].xyz*vec3(1,-1,1), U=F.row[1].xyz*vec3(-1,1,-1);
    vec2 dir=vec2(dot(b.xyz,R),dot(b.xyz,U));
    uv=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    pos=a.xyz-F.cam.xyz;
    if(kind>=8 && kind<=12) {
        float t=phase.x/phase.y;
        vec2 v=.5*uv;
        if(kind==12) {
            // Forward billow, retaining its breadth when looking along the bore.
            vec2 aim=dir/max(.001,length(dir));
            if(length(dir)<.001) aim=vec2(1,0);
            v=mat2(aim,vec2(-aim.y,aim.x))*vec2((.39+length(dir))*.68*uv.x,.47*uv.y)+dir*.42;
            phase.y=length(dir);
        } else {
            vec3 L=fieldLight(a.xyz);
            if(kind==11) L+=mix(vec3(.36,.43,.49),vec3(.025,.034,.05),F.hour.x)*(.46+skyOpen(a.xyz));
            dye.rgb*=L;
            float angle=phase.w*(kind>=10?.065:.3);
            v.y+=kind==8?.156:kind==9?.302:.4115;
            v=mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*v;
            if(kind<=9) {
                float jet=exp(-3.8*t);
                v+=dir*(.62*v.y+.55*dot(v,dir))*jet;
                v.y*=.82+.18*(1.-jet);
                v+=F.breeze.xz*F.breeze.w*t*.22;
            }
            if(phase.z<.5) uv.x=-uv.x;
        }
        pos+=(R*v.x+U*v.y)*b.w;
        gl_Position=clip_pos(pos);
        return;
    }
    if(kind==15) {
        pos+=vec3(uv.x,0,uv.y)*(70.+phase.x*683.);
        dye.rgb*=fieldLight(a.xyz);
        gl_Position=clip_pos(pos);
        return;
    }
    if(kind==13) {
        const int cube[14]=int[14](0,1,2,3,7,1,5,0,4,2,6,7,4,5);
        int h=cube[gl_VertexID];
        vec3 v=vec3(h&1,h>>1&1,h>>2)*2.-1.;
        v*=vec3(b.x,1.,.67)*b.w*(.65+.48*rnd(uint(h)+uint(phase.z*777.)));
        float f=phase.w, l=phase.z*6.28+f*.51;
        v.xy=mat2(cos(f),sin(f),-sin(f),cos(f))*v.xy;
        v.xz=mat2(cos(l),sin(l),-sin(l),cos(l))*v.xz;
        pos+=v;
        dye.rgb*=fieldLight(a.xyz);
        gl_Position=clip_pos(pos);
        return;
    }
    if(kind==14) {
        float t=float(gl_VertexID/2)*.25;
        uv.y=t;
        vec2 cross_=normalize(vec2(-dir.y,dir.x)+.0001);
        float w=max(b.w,length(pos)*.0019);
        pos-=b.xyz*t*(.84+1.86*phase.z);
        pos.y-=3.3*t*t;
        pos+=uv.x*w*(R*cross_.x+U*cross_.y);
        gl_Position=clip_pos(pos);
        return;
    }
    if(kind==16) dye.rgb*=fieldLight(a.xyz);
    vec3 l=b.xyz*vec3(1,-1,1);
    vec2 axis=vec2(dot(l,F.row[0].xyz),dot(l,F.row[1].xyz));
    float len=length(axis);
    axis=len>.1?axis/len:vec2(1,0);
    uv=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    vec2 q=axis*uv.x*max(b.w,len)+vec2(-axis.y,axis.x)*uv.y*b.w;
    gl_Position=clip_pos(a.xyz-F.cam.xyz+(q.x*F.row[0].xyz+q.y*F.row[1].xyz)*vec3(1,-1,1));
}
)GLSL";
const char* const chips_fs=R"GLSL(
in vec2 uv;
flat in vec4 phase;
in vec3 pos;
layout(binding=80) uniform sampler2D sheet;
layout(binding=82) uniform sampler2D zBuffer;
layout(location=192) uniform int soft;
vec2 frame(int bank, int id) {
    vec2 pixel=(.5+.5*uv)*127.+.5;
    vec2 cell=vec2(bank*8+id%8,(phase.z>=.5?8:0)+id/8);
    vec2 st=(cell*128.+pixel)/4096.;
    return vec2(textureLod(sheet,st,0.).r,textureLod(sheet,st+vec2(0,.5),0.).r);
}
float lobe(vec2 p, vec2 centre, vec2 radii) {
    vec2 q=(p-centre)/radii;
    return exp(-dot(q,q));
}
// Break up the last few pixels of a magnified sheet and the leading edge of foam.
float churn(vec2 p) {
    uvec2 i=uvec2(ivec2(floor(p))+32768);
    uint h=i.x+7919u*i.y;
    vec2 f=smoothstep(vec2(0),vec2(1),fract(p));
    return mix(mix(rnd(h),rnd(h+1u),f.x),mix(rnd(h+7919u),rnd(h+7920u),f.x),f.y);
}
flat in vec4 dye;
flat in int kind;
layout(location=0) out vec4 paint;
void main() {
    vec2 a=abs(uv);
    float r=dot(uv,uv), k=dye.a;
    vec3 rgb=dye.rgb;
    if(kind>=8 && kind<=11) {
        float t=phase.x/phase.y, index=clamp(63.*t+(kind==11?.58:0.),0.,62.999);
        vec2 art=mix(frame(kind-8,int(index)),frame(kind-8,int(index)+1),fract(index));
        k*=art.x*(1.-smoothstep(.55,1.,t));
        if(k<.002) discard;
        if(soft!=0) {
            float z=texelFetch(zBuffer,ivec2(gl_FragCoord.xy),0).r*2.-1.;
            float depth=F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2]);
            k*=smoothstep(0.,kind>=10?30.:56.,abs(depth)-1./gl_FragCoord.w);
        }
        vec2 u=uv*88.-vec2(0.,t*61.);
        float grain=churn(u)+.62*churn(2.27*u)-.81;
        if(kind==11) {
            rgb=min(rgb,vec3(.82,.97,1.08))*(.52+.55*art.y+.36*grain);
            k*=.76+.22*art.y;
        } else rgb*=kind==10 ? .39+.56*art.y : .71+.55*art.y;
        k=clamp(k*(1.+grain*(kind>=10?.81:.41)),0.,1.);
        if(kind>=10) k*=smoothstep(-.93,-.72,uv.y+.069*grain);
        paint=vec4(rgb*k,k); return;
    }
    if(kind==12) {
        // Combustion tongues share an origin, with a hotter and shorter core.
        vec2 q=uv;
        float seed=phase.z*44.;
        float root=-.62*phase.y;
        q.y+=.043*sin(q.x*19.+seed+sin(q.y*14.))+.025*cos(q.y*48.-q.x*26.);
        float heat=lobe(q,vec2(root,0),vec2(.23,.135));
        float gas=0.;
        for(int j=0;j<8;++j) {
            uint h=uint(phase.z*32768.)+uint(j)*31u;
            float len=.31+.7*rnd(h), tilt=(rnd(h+1u)-.5)*1.27;
            vec2 dir=normalize(vec2(1.,tilt));
            vec2 d=q-vec2(root,0.);
            vec2 p=vec2(dot(d,dir),dot(d,vec2(-dir.y,dir.x)));
            float wobble=.024*sin(23.*p.x+float(j)*11.);
            p.y+=wobble;
            float width=(.034+.068*rnd(h+2u))*max(.25,1.-p.x*.65);
            gas+=lobe(p,vec2(len*.53,0),vec2(.31*len,width));
            heat+=.39*lobe(p,vec2(len*.24,0),vec2(.19*len,width*1.48));
        }
        vec3 fire=vec3(3.9,.86,.077)*gas+vec3(8.,5.,2.25)*heat;
        fire+=vec3(.88,.25,.044)*lobe(q,vec2(-.06,0),vec2(.51,.38));
        paint=vec4(k*fire*(1.-smoothstep(.68,1.,max(a.x,a.y))),0.); return;
    }
    if(kind==15) {
        float t=phase.x/phase.y;
        vec2 u=uv*(.7+t)+phase.z;
        float wave=churn(8.*u)+.44*churn(28.*u)-.72;
        float d=length(uv)+.18*wave;
        float crest=1.-smoothstep(0.,.096,abs(d-.78));
        float wake=1.-smoothstep(.07,.93,d);
        float foam=clamp(.39+wave+.72*(churn(u*62.)-.5),0.,1.);
        k*=(1.-t)*foam*(.41*crest+.84*wake*(1.-t));
        paint=vec4(rgb*k,k);
        return;
    }
    if(kind==13) {
        if(k<fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))))) discard;
        vec3 n=normalize(cross(dFdx(pos),dFdy(pos)));
        paint=vec4(rgb*(.48+.71*max(dot(n,F.sun.xyz),0.)),1.); return;
    }
    if(kind==14) {
        float t=phase.x/phase.y;
        float v=exp(-(14.+29.*uv.y)*uv.x*uv.x);
        float bright=(1.-t)*pow(1.-uv.y,1.55);
        vec3 halo=vec3(1.7,.47,.05)*exp(-3.8*uv.x*uv.x);
        paint=vec4(bright*(halo+v*mix(vec3(12.,7.1,3.55),vec3(3.,.37,.025),smoothstep(0.,.54,t+uv.y*.53))),0.);
        return;
    }
    if(kind==16) {
        k*=1.-smoothstep(.3,1.,r+.24*uv.x*uv.y);
        rgb*=phase.w>.5 ? .58+1.8*exp(-7.*r) : .56+.75*step(.15,uv.y);
        paint=vec4(rgb*k,k);
        return;
    }
    if(kind==7) { paint=vec4(rgb*(1.-.7*F.hour.x),1); return; }
    if(kind==0) {
        float grit=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))));
        float curl=sin(7.*uv.x+3.*sin(5.*uv.y))*sin(6.*uv.y+uv.x);
        k*=max(0.,1.-r)*(.57+.39*curl+.21*grit);
    } else if(kind==2 || kind==6) {
        if(kind==6) {
            float a=atan(uv.y,uv.x);
            r*=1.55+.7*sin(7.*a+2.*sin(3.*a))+.32*sin(16.*a);
        }
        k*=max(0.,1.-r);
        rgb*=1.4+1.5*k;
    } else if(kind==3) {
        if(a.y>.46-.53*uv.x || uv.x<-.72+.37*uv.y) discard;
        rgb*=.53+.65*step(.29,a.y+.5*uv.x);
        k*=.86;
    } else if(kind==5) {
        rgb*=.46+1.15*exp(-11.*pow(abs(uv.y-.32),2.));
        if(uv.x<-.69) rgb*=.48;
    } else {
        k*=1.-smoothstep(.68,1.,r+.28*uv.x*uv.y);
        rgb*=.65+.42*step(.1,uv.y+.23*uv.x);
    }
    if(kind!=2 && kind!=6) rgb*=1.-.68*F.hour.x;
    paint=vec4(rgb*k,k);
}
)GLSL";
} } }
