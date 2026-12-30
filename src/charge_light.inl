R"GLSL(
// Closest point on the visible part of the sightline. The puff disappears
// behind a pillar with the tin, and curls up past it into the draught.
vec3 signal_light(vec3 rel,vec3 n,vec3 paint) {
    vec3 ray=rel/RM, result=vec3(0.);
    float inv=1./max(dot(ray,ray),.00001);
    for(int j=0;j<F.signalCount.x;++j) {
        vec4 tin=F.signals[j];
        float t=tin.w;
        vec3 a=(tin.xyz-F.cam.xyz)/RM+vec3(0.,.084,0.);
        vec3 d=a-ray;
        float r=dot(d,d), end=1.-smoothstep(13.62,14.,t);
        float flash=1.-smoothstep(.015,.134,t);
        float flicker=(.92+.08*sin(49.*t)+.09*sin(71.*t))*end;
        vec3 hue=mix(vec3(1.,.024,.005)*flicker,vec3(2.7,2.65,2.4),flash);
        if(r<20.25) {
            float f=1.-r/20.25;
            float face=max(0.,dot(n,d)*inversesqrt(r+.002));
            result+=hue*(paint+.037)*(.22+face)*f*f*6./(1.+r*.77);
        }
        vec3 e=ray*clamp(dot(a,ray)*inv,0.,1.)-a;
        float h=dot(e,e);
        if(h<1.44) result+=hue*(.046+flash*.26)*(1.-h/1.44)/(h+.009);
        vec3 axis=ray*vec3(1.,.26,1.), mid=a+vec3(.046,.56,0.);
        vec3 q=ray*clamp(dot(mid*vec3(1.,.26,1.),axis)/max(dot(axis,axis),.00001),0.,1.)-a;
        if(abs(q.x)<1. && abs(q.z)<1. && q.y>-.4 && q.y<1.82) {
            float y=q.y;
            q.xz-=vec2(.105*y+.053*sin(6.*y-3.*t),.067*sin(4.*y-2.*t));
            float cloud=max(0.,1.-t*.72);
            float width=.064+.14*max(y,0.)+cloud*min(.43,1.65*t);
            float w=dot(q.xz,q.xz)/(width*width);
            if(w<3.) {
                float billow=noise(vec2(q.x+q.z,y-t*.61)*8.+noise(q.xz*12.-t));
                float smoke=exp(-w)*smoothstep(-.17,.05,y)*(1.-smoothstep(.1,1.7,y))*
                    (1.-smoothstep(t*1.6,t*1.6+.25,y))*(.25+.75*billow)*end;
                result+=smoke*(vec3(.55,.45,.39)*cloud+vec3(.37,.095,.062)/(1.+3.*y*y));
            }
        }
    }
    return result;
}
)GLSL"
