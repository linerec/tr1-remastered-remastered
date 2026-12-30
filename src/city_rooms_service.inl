// Service rooms. Only the three named rooms set more.w negative.
// Light scattered on the view ray below the ventilator or glazed crown.
R"GLSL(
// Near-field falloff of the repeating iron lamp brackets, in room metres.
float bracket(vec3 p, vec3 normal) {
    float r = dot(p,p);
    return max(.16,-dot(normal,p)*inversesqrt(.01+r))*exp(-.17*r)/(.72+.65*r);
}
vec3 service_glow(int i, vec3 q, vec3 colour, vec3 n) {
    float kind = -rooms[i].more.w;
    if (kind<=0.) return vec3(0.);
    float warm = 0.;
    vec3 p = q;
    float sky = 0.;
    if (kind==1.) {
        p.z += 24.35;
        float s = sign(p.z);
        float x = clamp(16.*round((p.x*s-4.)/16.)+4.,-28.,20.)*s;
        warm = bracket(p-vec3(x,3.16,s*10.21),n);
        for (int j=0;j<2;j++)
            warm += bracket(p-vec3(x,6.95+4.5*float(j),s*14.32),n);
        warm += bracket(p-vec3(31.05,6.26,0.),n);
        sky = 1.17*exp(-dot(p.xz,p.xz)*.008);
    } else if (kind==2.) {
        p.z += 20.35;
        float s = sign(p.z);
        float x = clamp(12.*round((p.x-6.)/12.)+6.,-18.,18.);
        warm = bracket(p-vec3(x,6.43,s*3.68),n);
        warm += bracket(p-vec3(min(-7.83,x-1.83),7.08,s*5.5),n);
        warm += bracket(p-vec3(29.14,8.68,0.),n);
        sky = .76*exp(-dot(p.xz,p.xz)*.012)+.54*smoothstep(13.,21.,p.y);
    } else {
        p.z += 13.5;
        const float angles[5] = float[](2.,9.,13.,18.,22.);
        for (int j=0;j<5;j++) {
            float a = angles[j]*.26179939;
            warm += bracket(p-vec3(12.39*sin(a),-3.71,12.39*cos(a)),n);
        }
        warm += bracket(p-vec3(-1.57,-3.32,-11.99),n);
        sky = .49+2.95*smoothstep(-3.,32.,p.y);
    }
    return colour*(vec3(6.7,3.31,1.12)*warm+vec3(.43,.54,.65)*sky*mix(1.,.14,F.hour.x));
}
vec3 service_air(int i, vec3 c, vec3 q, vec3 rel) {
    float kind = -rooms[i].more.w;
    if (kind <= 0.) return c;
    vec3 v = room_way(i,rel)/RM;
    float d = length(v);
    vec3 origin = q-v;
    vec3 top = vec3(0.,rooms[i].hi.y,(rooms[i].hi.z+rooms[i].lo.z)*.5);
    if (kind == 3.) top.z = -13.5;
    vec3 axis = vec3(.115,-1.,.042);
    vec2 a = origin.xz-top.xz+(origin.y-top.y)*axis.xz;
    vec2 b = v.xz+v.y*axis.xz;
    float t = clamp(-dot(a,b)/max(.001,dot(b,b)),0.,1.);
    vec3 p = origin+t*v;
    float h = max(.0,top.y-p.y);
    float radius = (kind==2. ? 2.25 : 3.)+.07*h;
    float width = length(a+b*t)/radius;
    float path = min(1.,d*.14)*smoothstep(0.,.15,t)*(1.-smoothstep(.77,1.,t));
    float shaft = exp(-width*width*1.6-h*.079)*path;
    if (kind==3.) shaft += .86*exp(-length(q-top)*.17);
    float mist = 1.-exp(-d*(kind==2. ? .021 : .012));
    if (kind==2.) {
        // Sky entering through the single roof opening. Keep the wall lamps warm.
        float warm=smoothstep(.035,.35,c.r-c.b);
        c*=mix(vec3(.47,.54,.46),vec3(1.04,.94,.79),warm);
        return mix(c,vec3(.031,.05,.043),mist*.72)+vec3(.079,.203,.143)*shaft;
    }
    c = mix(c,vec3(.136,.158,.172),mist*.86);
    if (kind==2. || kind==1.) {
        vec3 lightPos = kind==2. ? vec3(29.14,8.68,-20.35) : vec3(31.05,6.26,-24.35);
        vec3 dl = lightPos-origin;
        vec3 e = dl-v*clamp(dot(dl,v)/max(.001,d*d),0.,1.);
        c += vec3(.82,.46,.17)*exp(-length(e)*.65);
    }
    return c+vec3(.34,.47,.58)*shaft*mix(1.,.23,F.hour.x);
}
vec3 service_fall(vec2 uv, float t) {
    float edge = abs(uv.x-.5);
    vec2 a = vec2(uv.x*27.+.29*sin(uv.y*19.-t*4.),sqrt(uv.y+.035)*21.-t*4.);
    if (edge>.45+.07*noise(a*2.)) discard;
    float v = noise(a)+.54*noise(a*2.6)+.32*noise(a*6.4);
    if (abs(uv.x-.5)>.41+.09*v) discard;
    return vec3(.33,.42,.48)*(.065+v*v+.22*noise(a*5.7))*(.73+.55*uv.y)*(1.-smoothstep(.24,.48,edge-.13*v));
}
)GLSL"
