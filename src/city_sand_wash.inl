// Part of city_gl.cpp. One quarter-block field for the time since the
// water last touched the sand. Right half holds positions of planted feet.
void wash_program() {
    static const char* upload =
#include "swash_upload.inl"
    ;
    program(st.p_swash,{shader(0x91B9,{upload},"swash")},"swash"); // JOY swash
    static const char* source =
R"GLSL(
layout(location=1) uniform vec4 ebbInfo;
#define SWASH_WEST ebbInfo.y
)GLSL"
#include "city_shore.inl"
#include "swash_read.inl" // JOY swash
R"GLSL(
layout(local_size_x=8,local_size_y=8) in;
layout(binding=4,rgba32f) uniform image2D marks;
layout(location=0) uniform vec4 clockInfo;
void main() {
    ivec2 k=ivec2(gl_GlobalInvocationID.xy);
    vec2 p=(vec2(k)+vec2(1312.5,.5))*256./434.;
    vec4 c=shoreAt(p);
    float t=clockInfo.x;
    float phase=abs(clockInfo.w);
    vec2 uv=swashUV(p);
    vec4 wash=swashSkin(uv,phase);
    float level=shoreLift(shoreWave(p,c,t),clockInfo.y);
    float elapsed=120.;
    if (clockInfo.w>0.) {
        for (int i=0;i<2;i++) for (int j=0;j<2;j++)
            imageStore(marks,k*2+ivec2(192+i,j),vec4(-1.));
        // Arriving on this beach, reconstruct the preceding wave group.
        for (int i=1;i<60 && wash.w<.5;i+=2) {
            if (shoreLift(shoreWave(p,c,t-float(i)),clockInfo.y)+c.y>=0.) {
                elapsed=float(i);
                break;
            }
        }
    } else elapsed=min(120.,imageLoad(marks,k).x+clockInfo.z);
    if (wash.w>.5) {
        vec4 w=swashWater(uv,phase);
        // (Under water sand is no mirror: the water over it has the sky in it already.)
        imageStore(marks,k,vec4(w.x>=.003 ? 0. : elapsed,wash.y*(1.-smoothstep(.002,.010,w.x)),wash.z,wash.x*(1.-smoothstep(.001,.012,w.x))));
    } else imageStore(marks,k,vec4(level+c.y>=0. ? 0. : elapsed,-1.,level,0.));
}
)GLSL";
    program(st.p_wash,{shader(0x91B9,{"#version 450 core\n",source},"last wave")},"last wave");
}

void stamp(float x,float y,float z,float yaw,float time) {
    if (!st.wash || !st.beach.covers(x,z) || fabsf(st.beach.at(x,z)-y)>72.f) return;
    // The footprint grid has twice the resolution of the wash. Neighbour
    // overhangs at a 60 cm stride must not trim the preceding heel.
    const int i = int(x/128)-2624, j = int(z/128);
    if (i<1 || j<1 || i>=383 || j>=1023) return;
    const float mark[4] = {x/434.f,z/434.f,yaw,time};
    // Overhang into adjacent texels only when the toe can cross an edge.
    const int l = int(x)%128 < 68, r = int(x)%128 > 60;
    const int a = int(z)%128 < 68, b = int(z)%128 > 60;
    float row[9][4];
    for (auto& v:row) memcpy(v,mark,sizeof mark);
    gl.TextureSubImage2D(st.wash,0,192+i-l,j-a,1+l+r,1+a+b,0x1908,0x1406,row);
}

void wash(const FrameBlock& frame, int day) {
    if (!st.p_wash || !st.wash || frame.coast[0][2]<1.5f) { st.pressed=0; return; }
    const float time=frame.cam[3], dt=time-st.wash_at;
    const bool first=day!=st.wash_day || dt<0 || dt>4.f || fabsf(frame.hour[3]-st.wash_hour)>.24f;
    gl.BindTextureUnit(88,st.wash);
    gl.BindSampler(88,0);
    if (first || dt>(frame.coast[0][2]>2.5f ? .025f : .16f)) { // JOY swash
        const float info[4]={time,frame.coast[0][1],dt,frame.coast[0][2]*(first ? 1.f : -1.f)};
        gl.UseProgram(st.p_wash);
        gl.ProgramUniform4fv(st.p_wash,0,1,info);
        gl.ProgramUniform4fv(st.p_wash,1,1,frame.ebb);
        gl.BindImageTexture(4,st.wash,0,0,0,0x88BA,0x8814);
        gl.DispatchCompute(24,64,1);
        gl.MemoryBarrier(0x08 | 0x20 | 0x100);
        gl.BindImageTexture(4,0,0,0,0,0x88BA,0x8814);
        st.wash_at=time;
        st.wash_hour=frame.hour[3];
        st.wash_day=day;
    }
    if (frame.body_at[3]>0.f) for (int i=0;i<2;i++) {
        const float* heel=frame.body[9+i*6];
        const float* toe=frame.body[11+i*6];
        const float x=frame.cam[0]+toe[0], z=frame.cam[2]+toe[2], y=frame.cam[1]+toe[1];
        float* prev=st.planted[i];
        if (fabsf(st.beach.at(x,z)-y)<49.f && (first || std::hypot(x-prev[0],z-prev[1])>148.f)) {
            const float yaw=atan2f(toe[0]-heel[0],toe[2]-heel[2]);
            stamp(x-37.f*sinf(yaw),y,z-37.f*cosf(yaw),yaw,time);
            prev[0]=x; prev[1]=z;
        }
    }
    for (int i=0;i<st.pressed;i++) {
        const auto& a=st.steps[i];
        stamp(a[0],a[1],a[2],a[3],time);
    }
    st.pressed=0;
}
