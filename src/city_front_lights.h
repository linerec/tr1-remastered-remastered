// Shared by the lamp glass, pools, halos and sandLights. Positions in city
// xyz (y up), colours linear, start in seconds after the pier relay.
// Wheel radius 17.5 m. Pier posts every 26 m from x=14, bearing 94 degrees.
R"GLSL(
struct FrontLight { vec3 p; vec3 rgb; float start; };
const FrontLight frontLights[5] = FrontLight[5](
    FrontLight(vec3(329.4*1024.,9210.,74.6*1024.),vec3(1.,.49,.18),8.4),
    FrontLight(vec3(331.45*1024.,2820.,86.73*1024.),vec3(1.,.038,.32),9.2),
    FrontLight(vec3(331.45*1024.,4034.,86.73*1024.),vec3(.029,.73,1.),9.2),
    FrontLight(vec3(337.4*1024.,2213.4,87.5*1024.),vec3(1.,.536,.226),0.),
    FrontLight(vec3(387.46*1024.,1900.,86.55*1024.),vec3(1.,.61,.27),8.9)
);
float frontOn(float delay) { return smoothstep(delay,delay+.12,F.front.x); }
float frontPower(int i) {
    float power=frontOn(frontLights[i].start);
    if ((i==0 || i==4) && F.front.y<.5) return 0.;
    if (i==1 || i==2) power*=.81+.19*sin(1.32*F.cam.w+float(i)*2.4);
    return power;
}
// Two branches fed from the pier gate. Negative means an ordinary town light.
float frontDelay(vec3 p) {
    vec2 uv=p.xz/1024.;
    if (uv.x<321. || uv.y<1. || uv.y>109.) return -1.;
    if (distance(uv,vec2(387.467,86.55))<3.05) return frontLights[4].start;
    if (uv.x>337. && uv.x<440. && abs(uv.y-87.5+.07*(uv.x-337.4))<10.)
        return min(7.88,max(0.,(uv.x-337.4)*.0788));
    if (uv.x>344.) return -1.;
    if (abs(uv.x-329.4)<3.3 && abs(uv.y-74.6)<8.) return frontLights[0].start;
    if (uv.x<333. && uv.y>81. && uv.y<102.) return frontLights[1].start;
    return min(7.88,abs(uv.y-87.5)*.096);
}
float frontLamp(float delay) {
    return delay==8.9 ? frontPower(4) : delay==8.4 ? frontPower(0) : (delay==9.2 ? frontPower(1) : frontOn(delay));
}

vec3 lanternOrigin() { return vec3(406.774*1024.,22.7*434.,181.508*1024.); }
vec3 lanternAxis() {
    float a=.785398163*F.cam.w;
    return normalize(vec3(sin(a),-.094,cos(a)));
}
float beaconPower() { return max(smoothstep(.17,.58,F.year.y),frontOn(0.)); }
void frontSpill(vec3 p,vec3 paint,inout vec3 emit) {
    if (F.front.x>8. && abs(p.z-86.*1024.)<25.*1024. && p.x<350.*1024.) {
        vec3 light=vec3(0.);
        for (int i=1;i<=2;i++) {
            vec3 d=(p-frontLights[i].p)/434.;
            d.z-=clamp(d.z,-9.,9.)+(i==1 ? -2.4 : 2.4);
            float k=max(0.,1.-dot(d,d)/435.);
            light+=frontLights[i].rgb*(frontPower(i)*k*k/(1.+.032*dot(d,d)));
        }
        // Bounce off the seaward rail, under the parapet.
        vec3 wash=(p-vec3(338.*1024.,820.,86.73*1024.))/434.;
        if (abs(wash.z)<14.) {
            float soft=exp(-.018*dot(wash.xy,wash.xy)-.012*wash.z*wash.z);
            light+=soft*mix(frontLights[1].rgb,frontLights[2].rgb,smoothstep(-4.,5.,wash.z))*frontPower(2)*.54;
        }
        emit+=(paint+.083)*light*.70;
        vec3 hub=(p-frontLights[0].p)/434.;
        vec2 radial=vec2(hub.y,dot(hub.xz,vec2(.069756,.997564)));
        float r=length(radial);
        float rim=abs(r-17.5);
        if (abs(hub.x)<4. && r<20.) {
            float sunburst=pow(abs(cos(10.*atan(radial.x,radial.y))),12.);
            float star=(1.-smoothstep(.55,1.3,r))*(.64+sunburst);
            emit+=frontPower(0)*frontLights[0].rgb*(star*1.84+paint*(.11+.58*exp(-rim*rim*.68)));
        }
    }
    if (p.z>55.*1024. && beaconPower()>.01) {
        vec3 d=(p-lanternOrigin())/434., axis=lanternAxis();
        float along=dot(d,axis), r=.94+.054*max(along,0.);
        vec3 off=d-axis*along;
        float k=(1.-smoothstep(.02,1.,dot(off,off)/(r*r)))*smoothstep(0.,4.,along)*(1.-smoothstep(255.,370.,along));
        emit+=beaconPower()*k*vec3(.76,.88,1.)*(paint*1.24+.105);
    }
}
)GLSL"
