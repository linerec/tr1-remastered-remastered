// The moving front, older strands stranded above it and the hollow cells
// between the strands. SHORE_NOISE is the host shader's value noise.
R"GLSL(
float shoreFroth(vec2 p,vec4 c,vec4 wave,float t,float h,float fine,float contact,float deep) {
    float bank=wave.w;
    float post=max(0.,c.w-.19);
    float gap=min(post,max(0.,abs(c.x)-.12)+bank*5.);
    if (bank<.01 && gap>2.6) return 0.;
    vec2 drift=p+vec2(.18*sin(t*1.16+c.x*.71),.06*t);
    float lace=SHORE_NOISE(drift*3.17);
    float fleck=SHORE_NOISE(drift.yx*13.7+lace);
    float cell=lace+.56*(fleck-.5);
    float holes=mix(.67,.13+.87*smoothstep(.26,.66,cell),fine);
    float l=gap+.29*(cell-.5)+.078*sin(p.x*7.+p.y*3.9-t*2.4);
    float slap=.5+.5*cos(t*2.83+dot(p,vec2(.73,1.21)));
    float seam=1.-smoothstep(.035,.24+.31*slap,l);
    float ripple=cos(l*14.-t*4.6);
    float foam=(seam*(.42+.53*slap)+.35*exp(-1.34*gap)*smoothstep(.44,.96,ripple))*holes;
    if (post<1.48) {
        float run=fract(.89*t+.17*sin(t*.78));
        float radius=post-.11-run*1.21+.071*(fleck-.5);
        foam+=.52*holes*(1.-run)*exp(-radius*radius*79.);
    }
    if (bank>.01) {
        // A crest needs water under it. What runs out over the flat sand keeps
        // only the net a spent wave leaves: thin strands round open cells.
        float body=smoothstep(.10,.34,deep);
        vec2 warp=drift+vec2(.45,-.38)*lace;
        float a=abs(SHORE_NOISE(warp*2.3+vec2(3.1,0.))-.5);
        float b=abs(SHORE_NOISE(warp.yx*5.9+vec2(0.,1.7))-.5);
        float net=max(1.-smoothstep(.012,.085,a),.8*(1.-smoothstep(.01,.10,b)));
        net*=smoothstep(.40,.66,SHORE_NOISE(drift*vec2(.61,.47)+vec2(1.9,0.)))*(.55+.45*fleck)*(.35+.65*fine);
        float line=smoothstep(.29,.95,wave.y+.35*(cell-.5));
        float set=smoothstep(.18,.79,wave.x);
        float broken=smoothstep(.28,.68,cell);
        float comb=line*set*(1.-smoothstep(4.1,11.,c.x))*body;
        float edge=(1.-smoothstep(0.,.06,contact+.05*(cell-.5)))*(.35+.65*broken)*smoothstep(.35,.75,lace+.2);
        foam+=bank*(holes*comb*(.15+.85*broken)+net*wave.z*mix(.62,.35,body)+.22*net*(1.-body)+.5*edge);
    }
    return min(1.,foam)*mix(1.,smoothstep(0.,.022,deep),bank);
}
)GLSL"
