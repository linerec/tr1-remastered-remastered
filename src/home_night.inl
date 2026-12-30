// Level zero only. Layer numbers are local to a TRG and may exceed 255.
// Inspect each lantern mesh once at load, then send only nearby lights.
// Lamp coordinates, shade on surfaces and sky directions all use world axes.
namespace home_night {
constexpr int bulb_id = 6322;
constexpr int nearby = 12;
struct Lamp {
    int room;
    float x, y, z;
    int n;
};
struct Map {
    float pairs[5][4] = {}; // two (ordinary, illuminated) layer pairs per row
    int bulbs = 0;
    std::vector<Lamp> lights;
    void add(int room, const int16_t* p) {
        for (auto i = lights.rbegin(); i != lights.rend() && i->room == room; ++i) {
            float x = p[0] - i->x, y = p[1] - i->y, z = p[2] - i->z;
            if (x*x + z*z > 256.f*256.f || fabsf(y) > 320.f) continue;
            const float f = 1.f / ++i->n;
            i->x += x*f; i->y += y*f; i->z += z*f;
            return;
        }
        if (lights.size() < 2048)
            lights.push_back({room, float(p[0]), float(p[1]), float(p[2]), 1});
    }
};
struct Uniforms {
    GLint time = -1, pairs = -1, lamps = -1, info = -1;
    GLint shower=-1, cars=-1, car_ext=-1, car_lamp=-1, project=-1, snow=-1;
    GLint lying=-1, snowmap=-1, snowo=-1;   // home_snow.inl
    GLint atm=-1, veil=-1;   // home_sky.inl
    GLint glow=-1;  // city_game.h her_light()
    GLint dry=-1, drys=-1;   // home_rain.inl rk_dry()
    GLint over=-1, over_at=-1;   // and rk_under()
    void locate(GLuint q) {
        atm=g.GetUniformLocation(q,"uAtmHaze");
        veil=g.GetUniformLocation(q,"uAtmVeil");
        glow=g.GetUniformLocation(q,"uCityGlow");
        dry=g.GetUniformLocation(q,"uDry[0]");
        drys=g.GetUniformLocation(q,"uDryN");
        over=g.GetUniformLocation(q,"uOver");
        over_at=g.GetUniformLocation(q,"uOverAt");
        shower=g.GetUniformLocation(q,"uShowers");
        snow=g.GetUniformLocation(q,"uSnowAir");
        lying=g.GetUniformLocation(q,"uSnowFall");
        snowmap=g.GetUniformLocation(q,"uSnowMap");
        snowo=g.GetUniformLocation(q,"uSnowMapO");
        cars=g.GetUniformLocation(q,"uHomeCar[0]");
        car_ext=g.GetUniformLocation(q,"uHomeCarExt[0]");
        car_lamp=g.GetUniformLocation(q,"uHomeCarLamp[0]");
        project=g.GetUniformLocation(q,"uHomeProj");
        time = g.GetUniformLocation(q, "uHomeTime");
        pairs = g.GetUniformLocation(q, "uHomePair[0]");
        lamps = g.GetUniformLocation(q, "uHomeLamp[0]");
        info = g.GetUniformLocation(q, "uHomeInfo");
    }
};
daylight::Light light = {};
struct Frame {
    weather::Fall rain{};
    float gold=-1;   // home_tone.h: what tick() said
    float snowfall=0, cover=0, pools=0, mist=0;
    float lie[4]={};   // home_snow.inl: lying 0..1, falling 0..1, -, the snow map is bound
    float atm[4]={1.f,1.f,1.f,0.f};   // home_sky.inl: the haze's colour by the hour and the weather
    float veil[4]={};                 // and the fog's, with how much of it there is
    int cars=0;
    float engine[weather::visible*2][4]={};
    float engine_ext[weather::visible][4]={};
    float engine_lamp[weather::visible*2][4]={};
    float seconds=0;
    void traffic(const float* eye) {
        cars=0;
        if(!eye)return;
        const float share=g_base ? float(*reinterpret_cast<const int32_t*>(g_base+tr1::RVA_FRAME_FRAC))/256.f : 1.f;
        const auto fleet=weather::drawn(weather::channel().read(),share);
        const bool lit = (light.lamps>0 || rain.rate>0 || rain.wet>0);
        float dist[weather::visible]={};
        for(int i=0;i<fleet.count;++i){
            const auto& c=fleet.car[i];
            if(!lit && !c.hazard)continue;
            const float x=c.x-eye[0],z=c.z-eye[2];
            const float d=x*x+z*z;
            if(d>18432.f*18432.f || fabsf(c.y-eye[1])>6200.f)continue;
            int j=cars;
            if(cars<weather::visible)++cars;
            else if(d>=dist[--j])continue;
            while(j && dist[j-1]>d){
                dist[j]=dist[j-1];
                memcpy(engine[2*j],engine[2*j-2],2*sizeof engine[0]);
                memcpy(engine_ext[j],engine_ext[j-1],sizeof engine_ext[0]);
                memcpy(engine_lamp[2*j],engine_lamp[2*j-2],2*sizeof engine_lamp[0]);
                --j;
            }
            dist[j]=d;
            float f[4], r[4];
            weather::lamps_of(c,0,f);
            weather::lamps_of(c,1,r);
            const float pose[]={c.x+c.dz*f[3],c.y+f[0],c.z-c.dx*f[3],c.brake}, axis[]={c.dx,c.dz,f[1],f[2]},
                        tail[2][4]={{r[0]-f[0],r[1],r[2],r[3]-f[3]},{f[0],0,0,0}};
            memcpy(engine_lamp[j*2],tail,sizeof tail);
            memcpy(engine[j*2],pose,sizeof pose);
            memcpy(engine[j*2+1],axis,sizeof axis);
            weather::pack_car_lamp_ext(c, engine_ext[j]);
        }
    }
    float lamps[nearby][4] = {};
    int count = 0;
    void select(const Map& map, const float* eye) {
        count = 0;
        if (!eye || !map.bulbs || light.lamps <= 0.f) return;
        // Include a thirteenth distance, so a light fades before losing its slot.
        float cutoff = 16384.f;
        for (const Lamp& l : map.lights) {
            const float dx = eye[0]-l.x, dy = eye[1]-l.y, dz = eye[2]-l.z;
            const float d = sqrtf(dx*dx + dy*dy + dz*dz);
            if (d >= cutoff) continue;
            int j = count;
            if (count == nearby) {
                if (d >= lamps[j-1][3]) { cutoff = d; continue; }
                cutoff = lamps[--j][3];
            } else ++count;
            while (j > 0 && lamps[j-1][3] > d) {
                memcpy(lamps[j], lamps[j-1], sizeof lamps[0]);
                --j;
            }
            lamps[j][0] = l.x; lamps[j][1] = l.y; lamps[j][2] = l.z; lamps[j][3] = d;
        }
        for (int j = 0; j < count; ++j) lamps[j][3] = daylight::ease((cutoff-lamps[j][3])/1900.f);
    }
    void apply(GLuint q, const Uniforms& u, const Map& map, float inside) const {
        if (u.time < 0) return;
        const bool all=gold==3.f && tone::always();      // the old look of a level that is neutral now: the shaders have to turn it at noon, too
        const float t[4] = {all ? (std::max)(light.night,1e-5f) : light.night, light.amber, light.lamps, light.hour};
        g.ProgramUniform4fv(q, u.time, 1, t);
        if (u.atm >= 0) g.ProgramUniform4fv(q, u.atm, 1, atm);
        if (u.veil >= 0) g.ProgramUniform4fv(q, u.veil, 1, veil);
        // Kingsmere's rooms: boxes the weather stays out of. Whoever is in one still sees the rain through the window.
        static float room[32][4];
        bool within=false;
        int dry_rooms=city::rooms_dry(room,6,&within);
        dry_rooms+=home_gate::dry(room+4*dry_rooms,8-dry_rooms);     // the passage of the caves' entrance on the hill
        const float rooms[4]={float(dry_rooms),0.f,0.f,0.f};
        if(u.drys>=0)g.ProgramUniform4fv(q,u.drys,1,rooms);
        if(u.dry>=0 && rooms[0]>0.f)g.ProgramUniform4fv(q,u.dry,4*GLsizei(rooms[0]),room[0]);
        if(u.over>=0 && u.over_at>=0) {
            GLuint tex=0;
            float at[4]={};
            const GLint unit=69;                         // where the city has it bound
            if(!city::overhead(tex,at)) memset(at,0,sizeof at);
            g.ProgramUniform1iv(q,u.over,1,&unit);
            g.ProgramUniform4fv(q,u.over_at,1,at);
        }
        const float open=within ? 1.f : 1.f-city::shelter(), weather[4]={rain.rate*open,rain.wet*open,seconds,float(cars)};
        if(u.shower>=0)g.ProgramUniform4fv(q,u.shower,1,weather);
        if(u.glow>=0)g.ProgramUniform4fv(q,u.glow,1,city::her_light());
        const float flakes[4]={snowfall,cover,pools*open,mist*open};
        if(u.snow>=0)g.ProgramUniform4fv(q,u.snow,1,flakes);
        if(u.lying>=0){const float s[4]={lie[0],lie[1],seconds,lie[3]};g.ProgramUniform4fv(q,u.lying,1,s);}
        if(u.cars>=0 && cars)g.ProgramUniform4fv(q,u.cars,2*cars,engine[0]);
        if(u.car_ext>=0 && cars)g.ProgramUniform4fv(q,u.car_ext,cars,engine_ext[0]);
        if(u.car_lamp>=0 && cars)g.ProgramUniform4fv(q,u.car_lamp,2*cars,engine_lamp[0]);
        if (!all && light.night == 0.f && rain.wet<=0 && rain.rate<=0 && pools<=0 && mist<=0 && cars==0) return;
        const float data[4] = {float(map.bulbs), float(count), inside, gold};
        if (u.info >= 0) g.ProgramUniform4fv(q, u.info, 1, data);
        if (u.pairs >= 0 && light.lamps > 0.f) g.ProgramUniform4fv(q, u.pairs, 5, map.pairs[0]);
        if (u.lamps >= 0 && count) g.ProgramUniform4fv(q, u.lamps, count, lamps[0]);
    }
};
Frame frame;

// The base fog colour must be identical here and in the haze correction.
const char* const common = R"GLSL(
uniform vec4 uHomeTime; // night, amber, street lights, hour
uniform vec4 uShowers; // rain, road film, seconds, number of powered vehicles
uniform vec4 uHomeCar[12]; // position and braking, then XZ heading and lamp offsets
uniform vec4 uHomeCarExt[6]; // lamp_mask (bits 0..3 fl/fr/rl/rr), beam_mul, hazard, twin_lamps
uniform vec4 uHomeCarLamp[12]; // the tail lamps against those in front: lower by, half their distance, how far behind, to the right; then the front ones' height
// uHomeCar has the front lamps; at the other end they sit elsewhere.
void rk_tail(int i, inout vec4 c, inout vec4 b) {
    vec4 t=uHomeCarLamp[2*i];
    c.xz+=t.w*vec2(b.y,-b.x); c.y+=t.x; b.zw=t.yz;
}
uniform vec4 uAtmHaze; // the sky by the hour (home_sky.inl): rgb the haze over the photographed hour's, w on
uniform vec4 uAtmVeil; // in fog: its colour, and how far every haze has come to it
float rk_driving() { return max(uHomeTime.z,smoothstep(.04,.6,uShowers.x)); }
vec3 rk_horizon(vec3 c) {
    if (uAtmHaze.w > .5) return mix(c * uAtmHaze.rgb, uAtmVeil.rgb, uAtmVeil.w);
    return c * (mix(vec3(1.0), vec3(.045,.075,.15), uHomeTime.x)
                + vec3(.20,.044,-.012) * uHomeTime.y);
}
)GLSL";

// Before the room's normal lighting, so that specular highlights, the
// flashlight and the actual lamps can still add light after sunset.
const char* const surface = R"GLSL(
uniform vec4 uHomeInfo; // bulb layer, local lights, camera indoors, the golden hour (home_tone.h)
uniform vec4 uHomeLamp[12];
uniform sampler3D uFogAir;
uniform vec4 uFogO;
uniform vec4 uFogE;
float rk_inside(vec3 p) {
    if (uFogE.y < .5) return uHomeInfo.z;
    ivec3 c = ivec3(floor((p-uFogO.xyz) / vec3(1024.,128.,1024.) + vec3(0.,.5,0.)));
    if (any(lessThan(c, ivec3(0))) || any(greaterThanEqual(c, ivec3(uFogN.xyz+.5)))) return 0.;
    float a = texelFetch(uFogAir,c,0).r;
    if (a < .5 && c.y > 0) a = texelFetch(uFogAir,c-ivec3(0,1,0),0).r;
    return a < .5 ? uHomeInfo.z : (a < .8 ? 1. : 0.);
}

// Local coordinates follow the car, including player steering and reversing.
// Positive longitudinal distance is the front bumper. Two overlapping beams
// have a shallow upper cutoff so the houses are not lit up to their roofs.
vec3 rk_beam(vec3 p, vec3 normal, bool actor) {
    vec3 colour=vec3(0.);
    float drv=rk_driving();
    for(int i=0;i<int(uShowers.w);++i) {
        vec4 c=uHomeCar[i*2], b=uHomeCar[i*2+1], ext=uHomeCarExt[i];
        int mask=int(ext.x+.5);
        float hz=ext.z*step(.5,fract(uShowers.z*2.2));
        if(drv<=.001 && hz<=.001) continue;
        if(dot(p.xz-c.xz,b.xy)<0.) rk_tail(i,c,b);
        vec3 d=p-c.xyz;
        vec2 side=vec2(b.y,-b.x);
        float along=dot(d.xz,b.xy);
        float lat=dot(d.xz,side);
        float reach=abs(along)-b.w;
        float maxReach=(along>0. ? 6650.*ext.y : 1460.);
        if (reach < -32. || reach > maxReach) continue;
        float len=max(0.,reach);
        if(along>0.) d.y+=uHomeCarLamp[2*i+1].x*min(1.,len/1100.);       // from high up it is dipped the more, and meets the road where the others do
        float spread=along>0. ? 154.+.265*len : 210.+.53*len;
        float cut=smoothstep(-140.-len*.035,36.,d.y);
        float facing=actor?1.:.34+.66*max(0.,dot(normal,normalize(vec3(-b.x*sign(along),-.4,-b.y*sign(along)))));
        float fade=1.-smoothstep(.0,along>0.?6600.*ext.y:1430.,len);
        float sgn_lo=(ext.w>.5 ? -1. : 0.), sgn_hi=(ext.w>.5 ? 1. : 0.);
        for(float sj=sgn_lo; sj<=sgn_hi; sj+=2.) {
            int bit=(along>0. ? (sj>0. ? 1 : 0) : (sj>0. ? 3 : 2));
            bool on=((mask & (1 << bit)) != 0);
            if(!on && hz<=.001) continue;
            float across=lat - sj*b.z;
            vec2 q=vec2(across/spread,(d.y-.064*len)/(141.+len*.195));
            if (along<0.) q.y=d.y/351.;
            float a=exp2(-1.5*dot(q,q))*smoothstep(28.,145.,reach);
            if(on && drv>.001) {
                if(along>0.) colour+=vec3(4.75,3.86,2.58)*ext.y*a*fade*cut*facing*drv;
                else colour+=vec3(1.4,.035,.014)*a*fade*facing*(.45+1.7*c.w)*drv;
            }
            if(hz>.001) colour+=vec3(2.2,1.15,.08)*a*fade*facing*hz;
        }
    }
    return colour;
}
// Light the lenses on the actual vehicle surfaces before the bloom pass.
vec3 rk_lenses(vec3 base, vec3 p) {
    float drv=rk_driving();
    for(int i=0;i<int(uShowers.w);++i) {
        vec4 c=uHomeCar[i*2], b=uHomeCar[i*2+1], ext=uHomeCarExt[i];
        int mask=int(ext.x+.5);
        float hz=ext.z*step(.5,fract(uShowers.z*2.2));
        if(drv<=.001 && hz<=.001) continue;
        if(dot(p.xz-c.xz,b.xy)<0.) rk_tail(i,c,b);
        vec3 d=p-c.xyz;
        float along=dot(d.xz,b.xy);
        float gap=abs(along)-b.w;
        if (abs(gap)>31.) continue;
        float lat=dot(d.xz,vec2(b.y,-b.x));
        float sgn_lo=(ext.w>.5 ? -1. : 0.), sgn_hi=(ext.w>.5 ? 1. : 0.);
        for(float sj=sgn_lo; sj<=sgn_hi; sj+=2.) {
            int bit=(along>0. ? (sj>0. ? 1 : 0) : (sj>0. ? 3 : 2));
            bool on=((mask & (1 << bit)) != 0);
            vec2 xy=vec2(lat - sj*b.z, d.y);
            float lens=1.-smoothstep(.81,1.16,length(xy/vec2(43.,35.)));
            if(on && drv>.001) {
                vec3 col=along>0. ? vec3(1.8,1.47,.92)*ext.y : vec3(1.06,.01,.004)*(1.+c.w);
                base=mix(base,col,lens*drv);
            }
            if(hz>.001) base=mix(base,vec3(1.9,.92,.06),lens*hz);
        }
    }
    return base;
}

uniform vec4 uCityGlow;     // the light on her in Kingsmere, reckoned where she stands
// What was taken out of the light baked into the ground (home_tone.h): of the country's sun and shade so much; the coast and the hill had
// suns of several hues, orange beside white, and a neutral shade: there each hue was pressed together (kPressed) and is drawn apart again.
// A room says how much of its light is sun, of what colour, and how much of it lies under fresh snow.
vec3 rk_sunny = vec3(.5), rk_sunlight = vec3(1.,.917,.797);
float rk_golden = 1.;
vec3 rk_gold(vec3 world, bool actor) {
    if (actor) return vec3(1.17,1.,.68);
    if (world.x > 135680. && world.z < 108544.) {
        const vec3 lum = vec3(.2126,.7152,.0722);
        vec3 s = max(rk_sunlight / max(max(rk_sunlight.r, rk_sunlight.g), max(rk_sunlight.b, 1e-4)), vec3(1e-3));
        vec3 o = pow(s, vec3(1./.15));
        o *= dot(s, lum) / max(dot(o, lum), 1e-4);
        return mix(vec3(1.), clamp(o / s, vec3(1.,.85,.25), vec3(1.6,1.05,1.)), rk_sunny);
    }
    return mix(vec3(1.1325,1.0224,.7353), vec3(1.1221,.9869,.700), rk_sunny);
}
vec3 rk_local_light(vec3 world, vec3 normal, bool actor) {
    if (actor && uCityGlow.w > .5 && world.z > 499712.) return uCityGlow.rgb;
    float roof = rk_inside(world + normal*96.);
    // The cave beside the mountain's tunnel is the next stage's (stage_gate.cpp): Home's hour ends in the tunnel.
    float dark = uHomeTime.x;
    if (roof > .5 && uHomeInfo.x > .5 && world.z > -20480. && world.z < 24576. && world.x > 61440. && world.y < -14080.)
        dark *= smoothstep(150.*1024., 154.*1024., world.x);
    vec3 night = actor ? vec3(.235,.294,.408) : vec3(.105,.149,.254);
    vec3 ambient = mix(vec3(1.), mix(night, vec3(.89,.75,.60), roof), dark);
    float sun = actor ? .55 : clamp((uHomeTime.w < 12. ? normal.x : -normal.x) - normal.y*.42,0.,1.);
    // By day the light is white, in the data too; in its hours the gold comes back by what was taken out (home_tone.h).
    float tone = uHomeInfo.w, gold = tone > 1.5 ? tone-2. : tone;
    bool turned = tone > 1.5 || (actor && tone >= 0.);
    ambient += uHomeTime.y * (turned ? gold : 1.) * (1.-roof) * vec3(.51*sun,.145*sun,-.128);
    if (turned && gold > 0.) ambient *= mix(vec3(1.), rk_gold(world, actor), gold*rk_golden*(1.-roof));
    float bright = 0.;
    for (int i=0; i<int(uHomeInfo.y); ++i) {
        vec3 ray = uHomeLamp[i].xyz - world;
        vec3 q = ray * vec3(1./2350.,1./3500.,1./2350.);
        float fall = max(0.,1.-dot(q,q));
        float facing = actor ? .83 : max(0.,dot(ray,normal)*inversesqrt(1.+dot(ray,ray)));
        float cone = 1.-smoothstep(-180.,680.,ray.y);
        bright += uHomeLamp[i].w * cone * fall * fall * (.14 + facing);
    }
    ambient *= mix(vec3(1.),vec3(.51,.59,.71),uShowers.x*(1.-roof)*(1.-dark));
    return ambient + vec3(1.28,.676,.238) * uHomeTime.z * min(1.7,bright)
           + rk_beam(world,normal,actor)*(1.-roof);
}
)GLSL";

const char* const windows = R"GLSL(
uniform vec4 uHomePair[5];
vec3 rk_lantern(vec3 lit) {
    if (uHomeTime.z <= 0.) return lit;
    int layer = int(vLayer + .5);
    if (layer < 1 || (rk_lt(layer) & 32768u) == 0u) return lit;
    if (layer == int(uHomeInfo.x))
        return mix(lit, vec3(1.34,.862,.384), uHomeTime.z);
    float alt = 0.;
    for (int i=0; i<5; ++i) {
        vec4 pair = uHomePair[i];
        if (pair.x == float(layer)) alt = pair.y;
        if (pair.z == float(layer)) alt = pair.w;
    }
    if (alt < .5 || alt >= float(textureSize(sTex0,0).z)) return lit;
    vec2 uv = rk_pom ? fract(vTexCoord.xy + rk_pom_ofs) : vTexCoord.xy;
    vec3 lamp = textureGrad(sTex0, vec3(uv,alt), rk_pom_dx, rk_pom_dy).rgb;
    vec3 gain = max(vec3(0.),lamp - rk_get_base().rgb);
    // Keep the real frames and brickwork. Ignore differences at BC7 block edges.
    float pane = smoothstep(.028,.235,dot(gain,vec3(.67,.30,.03)));
    // Lamps that were already white at noon have almost no positive delta.
    pane = max(pane, smoothstep(.93,.99,min(lamp.r,lamp.g)));
    // Households light the front rooms first, then retire at different hours.
    // Angle wraps at midnight, so a lit room never jumps at the date change.
    float seed = clamp(vRock.y,0.,1.);
    float on = smoothstep(.65*seed,.28+.65*seed,uHomeTime.z);
    float hour = uHomeTime.w < 12. ? uHomeTime.w+24. : uHomeTime.w;
    float bed = 20.9+3.5*seed;
    float home = 1.-smoothstep(bed,bed+.32,hour)*(1.-smoothstep(29.+seed,30.+seed,hour));
    float power = mix(.67,1.,fract(seed*3.14));
    // A few unoccupied rooms, and different lamps behind neighbouring sashes.
    float warmth = smoothstep(.12,.72,fract(seed*7.39));
    vec3 tint = mix(vec3(.95,1.09,1.48), vec3(1.15,.98,.86), warmth);
    if (seed > .28) {
        power *= mix(.045,1.,home);
        power *= mix(.075,1.,smoothstep(.18,.30,fract(seed*13.73)));
    }
    return mix(lit, max(lit,lamp*tint), pane*on*power);
}
)GLSL";

// Transform the original cloud layer and its reflection using world direction,
// not screen coordinates. Moon and stars belong to the sharp sky only.
const char* const sky = R"GLSL(
vec3 rk_look(vec3 v) {
    return normalize(v.x*uHazeV[0].xyz + v.y*uHazeV[1].xyz + v.z*uHazeV[2].xyz);
}
vec3 rk_clouds(vec3 c, vec3 ray) {
    float alt = abs(ray.y);
    float rim = exp(-alt * 6.2);
    float setting = uHomeTime.w < 12. ? ray.x : -ray.x;
    float glow = pow(max(.0,setting),5.);
    float value = dot(c,vec3(.21,.72,.07));
    vec3 blue = mix(vec3(.0032,.0067,.021),vec3(.023,.045,.093),rim);
    blue *= .72 + .64*value;
    blue += vec3(.014,.021,.042)*value;
    vec3 c1 = mix(c,blue,uHomeTime.x);
    c1 *= mix(vec3(1.),vec3(.73,.57,.68),uHomeTime.y);
    c1 += uHomeTime.y * rim * (vec3(.26,.081,.037) + vec3(.51,.218,.042)*glow) * (.48+.75*value);
    return c1;
}
vec3 rk_stars(vec3 ray) {
    float alpha = smoothstep(.065,.28,-ray.y)*smoothstep(.77,1.,uHomeTime.x)*(1.-smoothstep(.0,.68,uShowers.x));
    if (alpha <= .0) return vec3(0.);
    // Tiny sky cells, anti-aliased for both the small test window and 4K.
    vec2 uv = ray.xz/(1.-ray.y)*84.;
    vec2 cell = floor(uv);
    vec3 h = fract(cell.xyx*vec3(.1031,.1030,.0973));
    h += dot(h,h.yzx+33.33);
    h = fract((h.xxy+h.yzz)*h.zyx);
    float d = length(fract(uv) - (.19+.62*h.xy));
    float size = clamp(23.*uRes.y,.019,.095);
    float star = (1.-smoothstep(.0,1.55*size,d))*smoothstep(.83,1.,h.z);
    float angle = uHomeTime.w * .26179939;
    vec3 moon = normalize(vec3(-sin(angle),-.62*cos(angle),.76));
    float r = length(ray-moon);
    float aa = uRes.y*1.35;
    float disc = 1.-smoothstep(.019-aa,.019+aa,r);
    return vec3(.71,.84,1.)*alpha*(.55*star + disc + .108*exp(-r*19.));
}
)GLSL";
} // namespace home_night
