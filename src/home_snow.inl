// Snow lying in Lara's Home (weather.h): inserted into the colour/depth pass with the rain (home_rain.inl), before it.
// Every surface under the open sky that faces up gets a layer: it starts in the low places, where the puddles lie in
// the rain, and closes over the rest as it goes on snowing. Where the snow map says something walked or drove, the
// ground shows again (snow_tracks.inl), with the snow pushed up beside it.
const char* const snowfall = R"GLSL(
uniform vec4 uSnowFall;   // x snow lying 0..1, y falling 0..1, z seconds, w the snow map is there
uniform sampler2D uSnowMap;
uniform vec4 uSnowMapO;   // the map: xy world x / z of its corner, z units per texel, w texels across
vec3 rk_snowfall(vec3 c,float depth) {
    if(uSnowFall.x<=.001 || depth>=.9999999)return c;
    vec3 eye=rk_eye();
    vec4 p=uIP*vec4(vUV*2.-1.,depth*2.-1.,1.);
    vec3 view=p.xyz/p.w;
    float dist=length(view);
    if(dist>60000.)return c;
    vec3 ray=rk_look(p.xyz);
    vec3 world=eye+ray*dist;
    // the surface's normal from the depth around it, turned to the world's axes (y points down)
    vec3 nv=normalize(cross(dFdx(view),dFdy(view)));
    vec3 n=uHazeV[0].xyz*nv.x+uHazeV[1].xyz*nv.y+uHazeV[2].xyz*nv.z;
    if(dot(n,ray)>0.)n=-n;
    float up=smoothstep(.42,.8,-n.y);
    if(up<=0. || !rk_open(world+vec3(0.,-48.,0.)))return c;
    vec2 xz=world.xz/1024.;
    float broad=rk_paving(xz*1.27), fine=rk_paving(xz*8.7), grain=rk_paving(xz*61.);
    float low=1.-(broad*.62+fine*.28+grain*.10);          // high where the ground is low: there it settles first
    float amount=smoothstep(low-.30,low+.12,uSnowFall.x*1.2)*up;
    float pressed=0., piled=0.;
    if(uSnowFall.w>.5) {
        vec2 uv=(world.xz-uSnowMapO.xy)/(uSnowMapO.z*uSnowMapO.w);
        if(all(greaterThan(uv,vec2(.002))) && all(lessThan(uv,vec2(.998)))) {
            vec4 m=textureLod(uSnowMap,uv,0.);
            pressed=m.r; piled=m.g;
        }
    }
    // a track: the wet ground again, darker, a little slush left in it
    c=mix(c,c*.74,pressed*amount*.6);
    amount*=1.-pressed*(.80+.14*grain);
    float night=uHomeTime.x;
    float lum=dot(c,vec3(.299,.587,.114));
    vec3 snow=mix(vec3(.84,.87,.93),vec3(.115,.15,.23),night);
    snow*=(.80+.16*fine+.10*grain)*(.74+.5*clamp(lum*1.6,0.,.52))*(1.+.22*piled);
    // lamp light and the low sun stay on it
    snow+=max(c-vec3(.42),vec3(0.))*.6;
    float near=1.-smoothstep(900.,5200.,dist);
    float glint=rk_random(floor(world.xz/7.)+floor(dot(ray,vec3(9.,4.,7.))*5.));
    snow+=vec3(.9,.95,1.)*pow(glint,48.)*near*(1.-.8*night)*.9;
    return mix(c,snow,amount);
}
)GLSL";
