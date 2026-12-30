// Only the four flooded chambers. The last opaque depth includes the fish.
// Light crossing the surface follows the sightline as far as that depth.
R"GLSL(
layout(location=86) uniform int uFlood;
layout(location=96) uniform vec4 uTrail[7];
float flooded_path(vec3 rel, float bed) {
    if (F.was_by.w<.5) return bed;
    vec3 a=(rel+F.was_by.xyz)*vec3(1.,-1.,1.);
    vec4 c=F.was_proj*vec4(dot(a,F.was_row[0].xyz),dot(a,F.was_row[1].xyz),dot(a,F.was_row[2].xyz),1.);
    vec2 uv=c.xy/max(1.,c.w)*.5+.5;
    if (c.w<1. || any(greaterThan(abs(uv-.5),vec2(.5)))) return bed;
    return clamp((was_far(uv)-c.w)*length(a)/(RM*c.w),.015,bed);
}
// Reflection of a suspended bracket. Swells spread it along the view ray.
// Shorter cross ripples break the reflected filament into separate flecks.
float bracket_image(vec3 eye,vec3 delta,vec2 chop) {
    vec3 h=normalize(delta)+eye;
    vec2 along=normalize(eye.xz+vec2(.0001));
    vec2 across=vec2(along.y,-along.x);
    vec2 d=vec2(dot(h.xz,across),dot(h.xz,along));
    d+=chop*vec2(.049,.077);
    d*=vec2(43.,8.);
    float r=dot(d,d);
    return exp(-r)*(.28+1.7*abs(chop.y))+.056/(1.+r*.21);
}
vec4 flood(int i, vec3 q, vec3 rel, vec2 wave, float foam, float t) {
    bool storm=uFlood==2;
    vec3 eye=room_way(i,normalize(-rel));
    vec2 p=q.xz, along=normalize(eye.xz+vec2(.0001));
    vec2 crossway=vec2(along.y,-along.x);
    vec2 chop=wave+vec2(.24*sin(9.8*p.y+2.3*p.x+t*1.13+wave.y*2.),
                         .32*sin(p.x*16.-p.y*5.5-t*2.8+wave.x*3.));
    chop+=.29*vec2(sin(33.*p.x-15.*p.y+t*4.),cos(54.*p.y+21.*p.x-t*3.));
    vec2 slope=.032*crossway*chop.x+.072*along*chop.y;
    float crestLight=0.;
    if (uTrail[0].z>0. && length(p-uTrail[0].xy)<7.8) {
        vec2 u=normalize(uTrail[0].xy-uTrail[1].xy+vec2(.00001));
        vec2 d=p-uTrail[0].xy;
        float x=dot(d,vec2(u.y,-u.x)), z=dot(d,u);
        float crest=z-.39+1.36*x*x+.079*chop.x;
        float wake=exp(-crest*crest*137.-x*x*2.7);
        crestLight=wake*(.057+.069*abs(chop.y))*uTrail[0].z;
        slope+=u*.18*wake*uTrail[0].z;
        for(int j=0;j<6;++j) {
            vec2 v=uTrail[j+1].xy-uTrail[j].xy;
            vec2 a=p-uTrail[j].xy;
            float s=clamp(dot(a,v)/max(.01,dot(v,v)),0.,1.);
            a-=v*s;
            float k=float(j)+s, radius=length(a)-.34-k*.105;
            slope+=a*.24*sin(24.*radius-1.8*uTrail[0].w)*exp(-radius*radius*10.-k*.42)*uTrail[j].z;
        }
    }
    vec3 up=normalize(vec3(slope.x,1.,slope.y));
    vec3 ray=reflect(-eye,up);
    vec4 seen=glimpsed(rel,vec3(0.,1.,0.),room_out(i,ray),.075);
    vec3 mirror=room_knee(room_shine(i,q,ray,.077));
    mirror=mix(mirror*.23,seen.rgb*.56,seen.a)*vec3(.84,.93,.76);
    float angle=clamp(dot(eye,up),0.,1.);
    float f=.037+.74*pow(1.-angle,4.);
    float path=flooded_path(rel,clamp((q.y-rooms[i].lo.y)/max(.07,angle),.24,28.));
    float rim=1.-smoothstep(.022,.19,path+.032*wave.x);
    crestLight+=rim*(.025+.044*noise(p*17.+vec2(t*.37,0.)));
    float opacity=1.-exp(-1.69*path);
    float sun=0., amber=0.;
    if (storm) {
        vec3 a=q+vec3(0.,0.,20.35);
        float side=sign(a.z);
        float x=clamp(round((a.x-6.)/12.)*12.+6.,-18.,18.);
        amber=bracket_image(eye,vec3(29.14,8.68,0.)-a,chop);
        amber+=bracket_image(eye,vec3(x,6.43,side*3.68)-a,chop);
        amber+=bracket_image(eye,vec3(a.x < -13. ? -19.22 : -7.22,7.08,side*5.5)-a,chop);
        vec2 shaft=a.xz-vec2(.115,.042)*(21.-q.y);
        sun=exp(-.11*dot(shaft,shaft));
    }
    vec3 light_=room_knee(room_air(i,q,up));
    vec3 deep=vec3(.0021,.0067,.0059)*(.52+light_)+vec3(.009,.036,.022)*sun;
    float base=f+(1.-f)*opacity;
    vec3 water=mix(deep,mirror,f/max(.03,base));
    water+=crestLight*(light_+.03)*smoothstep(-.44,.38,chop.x);
    water+=vec3(1.,.46,.118)*amber*(.12+.61*f)*rooms[i].o.w;
    float white=clamp(foam*.86,0.,.87);
    water=mix(water,(light_+.12)*vec3(.52,.59,.53),white);
    float alpha=max(white,f+(1.-f)*opacity);
    return vec4(finish(water,rel).rgb*alpha,alpha);
}
)GLSL"
#include "city_shore_room.inl"
