// fit_s_paving3.py stores two pairs of sheets for the large flags, a sheet of
// block paving, then the road wear. tArt clamps, so sample inside a wrap apron.
// Derivatives belong to the street, before course offsets and wrapping.
R"GLSL(
vec4 pavingSheet(float layer, vec2 at, vec2 dx, vec2 dy) {
    return textureGrad(tArt,vec3(.03125+.9375*fract(at),layer),.9375*dx,.9375*dy);
}

void footway(float layer, vec2 p, vec3 n, inout Surf s) {
    bool old = v_uv.x < -3., block = v_uv.x > 3.;
    float dist = (v_uv.y+7.35)/.42;
    float d2 = dot(v_rel,v_rel);
    float near_ = 1.-smoothstep(13500.*13500.,19530.*19530.,d2);
    vec2 m = p/434.;
    vec2 q = m*(block ? .25 : 1./6.);
    vec2 dx = dFdx(q), dy = dFdy(q);
    vec3 mean = block ? vec3(.260,.242,.210) : old ? vec3(.274,.254,.223) : vec3(.287,.267,.235);
    vec4 c = vec4(mean,block ? .907 : .95);
    vec3 a = vec3(0.,0.,.84);
    if (near_ > 0.) {
        float row = floor(q.y*(block ? 40. : 10.));
        float shift = rnd(uint(int(row)+65536)*2654435761u);
        // Break bond by half a unit on the next course. Each stone retains
        // its own colour, normal and cracks even across a chunk boundary.
        q.x += block ? .025*mod(row,2.) : .025*(floor(shift*40.)+.5*mod(row,2.));
        float l = layer+(block ? 4. : old ? 2. : 0.);
        c = mix(c,pavingSheet(l,q,dx,dy),near_);
        if (!block) {
            vec3 shape = pavingSheet(l+1.,q,dx,dy).rgb;
            vec3 decoded = pow(max(shape,vec3(.0001)),vec3(.454545));
            a = mix(a,vec3(decoded.xy*2.-1.,decoded.z),near_);
        }
    }
    float wear = noise(p*.0014);
    float path = 1.-smoothstep(.18,1.15,abs(dist-1.53-.35*wear));
    float seam = 1.-smoothstep(.01,.16,abs(abs(v_uv.x)-3.));
    float dirt = 1.-smoothstep(.27,.61,dist);
    // The grey of the exposed aggregate between the sand and the cement.
    vec3 stone = mix(c.rgb,vec3(dot(c.rgb,vec3(.213,.715,.072))),.32);
    s.c = stone*(.545+.145*wear)*(1.-.14*path-.32*seam-.22*dirt);
    s.ao *= c.a;
    s.rough = clamp(a.z-.09*path,.49,.98);
    s.n = normalize(n+vec3(a.x,0.,a.y));
    // Trodden gum and little dark spots outside public doors and bus stops.
    float px = (length(dx)+length(dy))*(block ? 4. : 6.);
    if (px < .08 && d2 < 7200.*7200.) {
        vec2 g = m*3.6;
        uint seed = hash(uint(int(floor(g.x))+65536)*7919u ^ uint(int(floor(g.y))+65536)*104729u);
        vec2 f = fract(g)-.5+.72*(vec2(rnd(seed),rnd(seed+1u))-.5);
        float r = length(f*vec2(.86,1.22));
        float gum = step(rnd(seed+2u),.021+.55*clamp((1.-v_ao)*14.,0.,1.));
        gum *= 1.-smoothstep(.035,.058+1.6*px,r);
        gum *= (1.-smoothstep(.008,.08,px))*(1.-smoothstep(5200.*5200.,7200.*7200.,d2));
        s.c = mix(s.c,vec3(.054,.048,.039)+step(.74,rnd(seed+3u))*.32,gum*.87);
    }
}

void rolledTar(Mat a, vec2 uv, vec3 n, inout Surf s) {
    // The coarse field replaces the old enlarged chippings and cellular
    // search. The two fine aggregate pictures keep their original scale.
    vec2 dx = dFdx(uv), dy = dFdy(uv);
    float d2 = dot(v_rel,v_rel);
    vec3 pos = vec3(uv,a.a.x);
    vec4 c = textureGrad(tColour,pos,dx,dy);
    vec4 h = textureGrad(tShape,pos,dx,dy);
    float k = -a.a.w;
    vec3 q = vec3(uv*k+.37,a.a.x+1.);
    float wide = noise(uv*.57+vec2(5.,9.));
    float share = smoothstep(.28,.72,wide);
    c = mix(c,textureGrad(tColour,q,dx*k,dy*k),share);
    h = mix(h,textureGrad(tShape,q,dx*k,dy*k),share);
    float layer = -material[31].a.w;
    vec4 weather = vec4(.49,.49,.49,.82);
    if (d2 < 19530.*19530. && layer > 0. && F.art.z > .5 && layer+5. < float(textureSize(tArt,0).z)) {
        float scale = 1./(14.*434.*a.a.y);
        float w = 1.-smoothstep(15624.*15624.,19530.*19530.,d2);
        weather = mix(weather,pavingSheet(layer+5.,uv*scale,dx*scale,dy*scale),w);
    }
    s.c = c.rgb*a.b.rgb*vec3(1.,.98,.961)*(.81+.25*wide)*(weather.rgb/.49);
    vec2 normal = h.xy*2.-1.;
    s.n = normalize(n+vec3(normal.x,0.,normal.y));
    s.rough = min(h.z,weather.a);
    s.ao *= h.w;
    s.metal = 0.;
}
)GLSL"
