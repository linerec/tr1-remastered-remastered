// JOY torch. The same depth includes the street, the room behind a door,
// passers-by and vehicles. Reconstruct in level axes, relative to the eye,
// in metres. Nothing in the town's material programs changes.
const char* const torch_vs = R"GLSL(#version 450 core
layout(location=0) uniform vec4 axes[3];
out vec3 ray;
void main() {
    vec2 q = vec2(gl_VertexID==1 ? 3. : -1.,gl_VertexID==2 ? 3. : -1.);
    ray = axes[0].xyz*q.x + axes[1].xyz*q.y + axes[2].xyz;
    gl_Position = vec4(q,0.,1.);
}
)GLSL";
const char* const torch_fs = R"GLSL(#version 450 core
layout(binding=81) uniform sampler2D picture;
layout(binding=82) uniform sampler2D depth;
layout(location=3) uniform vec4 lens;   // viewport corner and depth constants
layout(location=4) uniform vec4 bulb;
layout(location=5) uniform vec4 axis;
layout(location=6) uniform vec4 wall;
layout(location=7) uniform vec4 air;    // scatter, wet, water, colour available
layout(location=8) uniform vec4 window;  // lamp in clip space
in vec3 ray;
)GLSL"
R"GLSL(layout(location=9) )GLSL"
#include "torch_beam.inl"
R"GLSL(
out vec4 colour;
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy-lens.xy);
    float z = texelFetch(depth,pixel,0).r*2.-1.;
    float end = lens.w/(z-lens.z);
    vec3 point = ray*end;
    vec3 face = cross(dFdx(point),dFdy(point));
    vec3 eye = normalize(ray);

    // A shaft in the air. Project its brightest stretch onto the viewing
    // ray, shortening it against the wall and anything standing in front.
    float c = dot(eye,axis.xyz);
    vec3 across = axis.xyz-eye*c;
    float cross2 = dot(across,across);
    // Seen along the shaft its nearest stretch counts, not the far end: no dark eye in the middle.
    float t = clamp(-dot(bulb.xyz,across)/max(cross2,.0001),.03,axis.w*mix(.4,1.,smoothstep(.01,.14,cross2)));
    vec3 centre = bulb.xyz+t*axis.xyz;
    float along = clamp(dot(eye,centre),0.,max(0.,dot(eye,point)));
    vec3 mist = eye*along-bulb.xyz;
    float travel = dot(mist,axis.xyz);
    vec3 side = mist-travel*axis.xyz;
    // Path through a widening shaft, cut by the first visible face.
    // Looking straight along it gives little backscatter.
    float scatter = air.x*smoothstep(.025,.22,travel)*(1.-smoothstep(.65*axis.w,axis.w,travel))
                  *(.08+2.1*sqrt(cross2))/(1.+.021*travel*travel);
    float radial = dot(side,side)/(.004+travel*travel);
    float shaft = scatter*(.58*exp2(-19.*radial)+1.42*exp2(-129.*radial))*(1.-smoothstep(7.,10.,travel));
    if (uHalogen!=0) shaft += scatter*1.9*exp2(-266.*radial);

    vec3 d = point-bulb.xyz;
    float d2 = dot(d,d);
    float a = dot(d,axis.xyz);
    float stop = dot(d,wall.xyz)+wall.w;
    vec3 add = vec3(0.);
    if ((d2 < 100. || (uHalogen!=0 && d2<2025. && a*a>.915*d2)) && a > .12 && stop > -.14) {
        float r = sqrt(d2);
        vec3 l = -d/r;
        vec3 n = face*inversesqrt(max(dot(face,face),1e-24));
        if (dot(n,eye)>0.) n = -n;
        float lit = max(dot(n,l),0.);
        float ca = a/r;
        float spot = exp2(-10.*max(0.,1.-ca))*smoothstep(.54,.78,ca);
        float fall = (uHalogen!=0 ? 1.26 : 1.)*spot*(1.-smoothstep(7.,10.,r))/(1.+d2*.045);
        float hot = torch_hot(ca,r);
        // Most of the light on wet flats goes away from the observer.
        float levelness = n.y*n.y;
        float shore = levelness*(1.-smoothstep(1.6,3.2,window.w-point.y));
        float grazing = smoothstep(.025,.34,lit);
        fall += 3.6*hot*mix(1.,(.16+.84*grazing)*(1.-.82*shore),levelness);
        vec3 paint = texelFetch(picture,pixel/2,0).rgb;
        // Divide out the local pool of street light, keeping the ratios
        // between channels and the dark joints between bright stones.
        vec3 pool = air.w>0. ? textureLod(picture,(vec2(pixel)+.5)/textureSize(depth,0),4.).rgb : paint;
        float light = dot(pool,vec3(.21,.72,.07));
        // A short shadow under a car and behind somebody crossing the beam.
        // Disregard foreground depth nearer than the bulb (her own back).
        float visibility = 1.;
        vec2 uv = (vec2(pixel)+.5)/textureSize(depth,0);
        for (int i=1; i<=5; ++i) {
            float k = float(i)*.16;
            float w = mix(end,window.z,k);
            vec2 at = mix(uv*end,window.xy,k)/w;
            if (w <= .1 || any(lessThan(at,vec2(0.))) || any(greaterThan(at,vec2(1.)))) break;
            float h = lens.w/(textureLod(depth,at,0.).r*2.-1.-lens.z);
            // A thin railing should not leave five silhouettes. Give
            // strong weight to contacts, weaker to each distant sample.
            float gap = w-h;
            float weight = mix(.94,.19,smoothstep(.17,.92,gap));
            visibility *= 1.-weight*smoothstep(.025,.14,gap)*smoothstep(-.08,.07,h-window.z);
        }
        // A shut room can have only one or two code values left in
        // the mirror. Use its remaining luminance, not a coloured veil.
        float dark = 1.-smoothstep(.0005,.011,light);
        paint = mix(paint,vec3(dot(paint,vec3(.21,.72,.07))),dark);
        float peak = max(paint.r,max(paint.g,paint.b));
        float gain = (1.75+4.9*n.y*n.y)/(mix(.045,.0016,dark)+1.35*light);
        float shine = air.y*n.y*n.y*pow(max(0.,dot(reflect(eye,n),l)),18.);
        float raw = (gain*lit+3.*shine)*fall*visibility;
        // Soft shoulder preserves the texture in a white door or a shop window.
        float headroom = max(.001,.87-peak);
        float fade = smoothstep(-.14,-.035,stop);
        if (wall.w>0.) fade *= mix(1.,smoothstep(-.14,min(3.,axis.w*.32),stop),1.-smoothstep(.16,.58,lit));
        add = paint*(raw*headroom/(headroom+peak*raw))*smoothstep(.12,.36,a)*fade;
    }
    vec3 tint = mix(uHalogen!=0 ? vec3(1.,.74,.43) : vec3(1.,.94,.84),vec3(.46,.89,1.),air.z);
    colour = vec4((add+shaft)*tint*bulb.w,0.);
}
)GLSL";
