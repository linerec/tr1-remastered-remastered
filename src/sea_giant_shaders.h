// The giant in the fog (sea_event.h), laid into the small picture of the fog (city_fog.inl) before anybody takes that up: it is never more than
// a shade in it. Every part is a round cone; how near the ray goes by its axis is worked out in one go, so the edge is as soft as the fog wants it.
#pragma once
namespace trmod { namespace city { namespace glsl {
const char* const giant_fs = R"GLSL(
const float NIGHT = .035;                               // the least light in the fog while it is there
layout(binding=87) uniform sampler2D tLight;
layout(binding=88) uniform sampler2D tFar;
layout(binding=86) uniform sampler3D tSmoke;
layout(location=0) uniform vec4 uHow;                   // points of the large picture to one, how dark it stands, how much the lightning lights, seconds
layout(location=1) uniform vec4 uFlash;                 // the way to it; the light in the eye
layout(location=2) uniform vec4 uEye[2];                // its middle from the lens, how large; whither it looks, how far the lid is down
layout(location=4) uniform ivec4 uMany;                 // parts, legs
layout(location=5) uniform vec4 uFoot[12];              // where they stand from the lens; how high lifted: then their knees; seconds since they came down
layout(location=17) uniform vec4 uSky;                  // how far the day has gone out of the fog, how far the sea has drawn back, how rough it is, 1: this stroke is seen
layout(location=18) uniform vec4 uPart[256];            // both ends from the lens and their radii; metres
layout(location=0) out vec4 oLight;
float smoke(vec3 p, float size, float lod) { return textureLod(tSmoke,p/size,lod).r; }
vec3 light_of(vec3 day, float lum) { return mix(day,lum*vec3(.76,.97,1.20),min(1.,1.5*uSky.x))*(1.-.80*uSky.x); }
void main() {
    ivec2 at = ivec2(gl_FragCoord.xy), px = min(ivec2(gl_FragCoord.xy*uHow.x),ivec2(F.port.xy)-1);
    vec4 was = texelFetch(tLight,at,0);
    float end = texelFetch(tFar,at,0).r/434.;
    vec2 ndc = (vec2(px)+.5)*F.port.zw*2.-1.;
    float vz = 1./F.proj[2][3], vx = (ndc.x-F.proj[2][0]*vz)/F.proj[0][0], vy = (ndc.y-F.proj[2][1]*vz)/F.proj[1][1];
    vec3 lv = F.row[0].xyz*vx+F.row[1].xyz*vy+F.row[2].xyz*vz, d = normalize(vec3(lv.x,-lv.y,lv.z));
    float T = uHow.w, gone = 1.-was.a, eye_up = (F.cam.y+2560.)/434.;                     // where one still sees the near things little of it is to be seen
    vec3 cam = F.cam.xyz/434.+vec3(0.,2560./434.,0.), light = was.rgb;
    float water = d.y < -1e-5 ? eye_up/-d.y : 1e9;                                        // where the ray meets the sea
    bool sea_ = water < end+8.+end*.03;                                                   // nothing stands before it there
    end = min(end,water);
    // The day goes out of the fog; what the lamps have put into it stays.
    vec3 day = min(light,F.fog.rgb*gone*1.45);
    float lum = dot(day,vec3(.25,.55,.20));
    // In the dead of night there is no day in it: then a pale light of its own stands in the fog, and the lamps along the shore grow small.
    vec3 lamps = (light-day)*(1.-.92*uSky.x);
    lum = max(lum,NIGHT*gone*min(1.,uSky.x*1.6));
    light = day+lamps;
    float roll = 1.+uSky.x*1.1*(smoke(cam+d*min(end,700.)+vec3(T*21.,0.,T*8.),1900.,0.)*.65+smoke(cam+d*min(end,420.)-vec3(T*14.,T*2.,0.),760.,0.)*.35-.5);
    light = light-day+light_of(day,lum)*mix(1.,roll,gone);
    // ---- the eye: first of all where it hangs
    vec3 ec = uEye[0].xyz, en = uEye[1].xyz;
    float R = uEye[0].w, es = dot(d,ec), eoff = length(d*es-ec), open = 1.-uEye[1].w;
    vec3 side = normalize(cross(vec3(0.,1.,0.),d)), up = cross(d,side), q_ = d*es-ec;
    vec2 w = vec2(dot(q_,side),dot(q_,up))/R;                                              // on its face: right, up
    float edge = mix(1.30,-1.30,uEye[1].w)-.36*w.x*w.x, lid = smoothstep(.07,-.07,w.y-edge);   // the lid comes from above, and is not straight
    float before = es > 0. ? smoothstep(R*1.04,R*.94,eoff)*lid*min(1.,uFlash.w*3.) : 0.;       // what is behind it is behind it
    // ---- what stands there
    float dark = 0., bright = 0., hides = 0.;                                             // in the fog's light, and cut out against lightning; before the eye
    for (int i=0;i<uMany.x;++i) {
        vec4 A = uPart[2*i], B = uPart[2*i+1];
        vec3 e = B.xyz-A.xyz;
        float de = dot(d,e), ee = dot(e,e), da = dot(d,A.xyz), ea = dot(e,A.xyz);
        float u = clamp((da*de-ea)/max(ee-de*de,1e-3),0.,1.), s = da+u*de;
        float before_ = s > end ? sea_ ? 0. : smoothstep(120.,330.,end) : 1.;                 // a ship before it is no paler than what looms behind it
        if (s < 20. || before_ <= 0.) continue;
        vec3 q = A.xyz+u*e-d*s;
        float r = mix(A.w,B.w,u), off = length(q);
        if (off > r*1.5+40.) continue;
        vec3 p = cam+d*s;
        bool trunk = i >= uMany.z && i < uMany.w;
        float rough = trunk ? (smoke(p+vec3(0.,T*2.,0.),620.,0.)-.5)*80. : (smoke(vec3(p.x,p.y*.35,p.z),70.,0.)-.5)*r*.16;
        float soft = 1.2+s*.0032+(trunk ? 20. : 0.), c = smoothstep(-soft,soft,r+rough-off);
        if (c <= 0.) continue;
        float round_ = .72+.28*sqrt(max(0.,1.-off*off/(r*r+1.)));
        // Fog lies before it: kilometres of it, and it drifts in veils.
        float h = p.y, way = exp(-s/2100.), cloud = smoothstep(330.,760.,h+240.*(smoke(p+vec3(T*7.,0.,T*3.),1500.,0.)-.5));
        float veil = 1.;
        for (int k=1;k<4;++k) {
            vec3 v = cam+d*s*(float(k)*.27);
            veil *= 1.-.62*smoothstep(.42,.78,smoke(v+vec3(T*(9.+4.*float(k)),T*1.3,T*(5.-3.*float(k))),260.+190.*float(k),0.));
        }
        float there = (s > es-R*.5 ? 1.-before : 1.)*before_;
        dark = max(dark,c*round_*way*(1.-.62*cloud)*veil*there);
        bright = max(bright,c*(.55+.45*way)*(1.-.35*cloud)*mix(1.,veil,.45)*there);
        if (s < es-R*.5 && s < end) hides = max(hides,c*veil);
    }
    float sky_ = smoothstep(.985,1.,gone);
    // ---- lightning behind all of it
    float fl = uHow.z;
    if (fl > .001) {
        float c = max(dot(d,uFlash.xyz),0.), a = acos(clamp(c,-1.,1.));
        vec3 v = cam+vec3(d.x,abs(d.y),d.z)*1400.;
        float torn = .62+.62*smoothstep(.2,.85,smoke(v,3100.,0.)*.7+smoke(v+300.,1100.,0.)*.3);
        float lit = (exp(-a*a/.13)*1.1+exp(-a*a/1.1)*.60+.16)*torn*(sea_ ? .34 : mix(.16,1.,smoothstep(120.,1500.,end)));      // what stands before it is black against it
        light += vec3(.70,.82,1.)*fl*lit*mix(.10,.56,gone);
        // The stroke itself, once in a while: a crooked line out of the cloud into the sea, two miles off.
        if (uSky.w > .5 && !sea_ && end > 2500.) {
            float el = asin(d.y), az = atan(d.x,d.z)-atan(uFlash.x,uFlash.z); az -= 6.2831853*floor(az/6.2831853+.5);
            float id = floor(T*.37)*7.3;
            for (int b=0;b<3;++b) {
                float k = float(b), y = el*13.+id+k*3.1, x = az+(k-1.)*.05*clamp((.42-el)*3.,0.,1.)*(k == 1. ? 0. : 1.);
                x += .040*(smoke(vec3(y*20.,id,k*31.),64.,0.)-.5)*2.+.013*(smoke(vec3(y*90.,id+9.,k*17.),64.,0.)-.5)*2.;
                float w = b == 1 ? .0016 : .0009, on = b == 1 ? smoothstep(.62,.50,el) : smoothstep(.14,.17,el)*smoothstep(.50,.42,el);
                light += vec3(.80,.90,1.)*fl*on*(exp(-x*x/(w*w))*1.6+exp(-abs(x)/.02)*.10)*(b == 1 ? 1. : .55)*gone*(1.-bright*.96);
            }
        }
    }
    light *= 1.-gone*clamp(mix(dark*uHow.y*2.2,bright*.90,clamp(fl*2.2,0.,1.)),0.,.93);
    // ---- the eye
    float glow = uFlash.w;
    if (glow > .001 && es > 0.) {
        float way = exp(-length(ec)/1500.);
        float face = es < end ? smoothstep(R*1.03,R*.93,eoff)*lid : 0.;
        vec2 g = w+vec2(dot(en,side),dot(en,up))*.45;
        float grain = .74+.36*smoke(vec3(w*46.,7.),70.,0.)-.20*exp(-dot(g,g)*4.)+.10*exp(-dot(g,g)*30.);      // a depth in it, darker by a breath
        float far_veil = 1.-.55*smoothstep(.42,.8,smoke(cam+d*es*.5+vec3(T*13.,0.,T*4.),420.,0.));
        vec3 moon = vec3(.84,.90,.88);
        float power = glow*way*mix(.62,.30,uSky.x);
        light = mix(light,light*.55,face*(1.-hides)*.6*gone);
        light += moon*power*face*grain*far_veil*(1.-hides)*gone;
        float halo = R*R/(R*R+eoff*eoff*2.6);
        light += moon*power*(halo*halo*.26+.05*exp(-eoff/(R*4.)))*(.10+.90*open)*gone*(es < end || sea_ ? 1. : .35)*(1.-.5*hides);
        // On the water: a long broken path of it.
        if (sea_) {
            vec3 b = vec3(d.x,-d.y,d.z), m = normalize(ec);
            float az = atan(b.x,b.z)-atan(m.x,m.z); az -= 6.2831853*floor(az/6.2831853+.5);
            float el = asin(b.y)-asin(m.y);
            vec3 wp = cam+d*water;
            float br = mix(1.,smoothstep(.34,.74,smoke(vec3(wp.x*2.,T*5.,wp.z*2.),46.,0.))*1.7,.35+.65*uSky.z), wide = atan(R*1.1,length(ec));
            light += moon*power*open*br*.55*exp(-az*az/(wide*wide*.5)-el*el/.12)*mix(.35,1.,gone);
        }
    }
    // ---- white water where a foot stands in the sea, a wall of it where one has just come down, and what runs off one that is lifted
    vec3 pale = light_of(day,lum)+vec3(.70,.82,1.)*fl*.25;
    for (int i=0;i<uMany.y;++i) {
        vec4 f = uFoot[i], kn = uFoot[6+i];
        float flat_ = max(length(d.xz),.02), s = dot(f.xz,d.xz)/(flat_*flat_);
        if (s < 20.) continue;
        vec3 p = cam+d*s;
        float across = length(d.xz*s-f.xz), hides_ = smoothstep(0.,1.,exp(-s/1300.)*1.2);
        if (sea_) {
            float r = length(d.xz*water-f.xz), wave = kn.w*11.;                          // a ring that runs outward
            float ring = smoothstep(100.,40.,r)*(1.-.7*smoothstep(.2,.6,f.w))+.8*exp(-pow((r-50.-wave)/14.,2.))*exp(-kn.w/9.);
            light += pale*ring*exp(-water/1300.)*.55*smoothstep(.25,.75,smoke(vec3(d.x*water+cam.x,T*8.,d.z*water+cam.z),30.,0.))*gone;
        } else if (s < end) {
            float up = 88.*exp(-kn.w/2.8)*min(1.,kn.w*2.5)+24., burst = smoke(vec3(p.x,p.y*.6-T*26.,p.z),52.,0.);
            float body = smoothstep(95.,30.,across)*smoothstep(up*(.35+1.1*burst),0.,p.y-3.);
            light = mix(light,pale*1.9,body*hides_*.62*(1.-smoothstep(.05,.35,f.w))*gone);
            if (f.w > .02 || kn.w < 0.) {
                float in_ = smoothstep(44.,12.,abs(dot(d.xz*s-kn.xz,normalize(vec2(-d.z,d.x))))+26.*(smoke(vec3(p.x,p.y*.5+T*20.,p.z),120.,0.)-.5)), top = kn.y+eye_up;
                float streak = .25+.75*smoothstep(.35,.80,smoke(vec3(p.x*2.2,p.y*.22+T*11.,p.z*2.2),64.,1.))*smoothstep(.2,.7,smoke(vec3(p.x*.7,p.y*.4+T*16.,p.z*.7),64.,0.));
                light = mix(light,pale*1.55,in_*streak*smoothstep(top,top*.8,p.y)*hides_*.34*smoothstep(.02,.3,f.w)*gone);
            }
        }
    }
    oLight = vec4(max(light,0.),was.a);
}
)GLSL";
} } }
