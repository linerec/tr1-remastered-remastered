R"GLSL(
    if (aMat==242u) p=vec3(0.);   // painted into the floor
    if (aMat==240u || aMat==241u) {
        bool pipe=r.a.w==-2.;
        float j=round((bP.x+(pipe ? 2.93 : 3.16))/(pipe ? .022 : .83));
        vec4 d=drip(pipe,j);
        float y=landing(pipe,d.x), high=lip(pipe)-y;
        float fall=sqrt(high/4.905), age=d.z-d.w+fall;
        vec2 axis=normalize(vec2(dot(F.row[0].xz,r.a.xy),dot(F.row[0].xz,vec2(r.a.y,-r.a.x)))+1e-7);
        p=vec3(d.x,y,d.y);
        if (aMat==240u) {
            float scale=smoothstep(-.29,0.,age);
            p.y+=high-4.905*max(age,0.)*max(age,0.);
            p.y+=aUV.y*(.006+.033*max(0.,age))*scale;
            p.xz+=axis*aUV.x*.0052*scale;
        } else {
            float s=clamp(d.z/.145,0.,1.);
            p.xz+=axis*aUV.x*(.019+.064*s)*(1.-step(.145,d.z));
            p.y+=.001+(aUV.y+1.)*.086*s*(1.-s);
        }
        if (pipe && j>2.) p=vec3(0.);
        n=vec3(0.,1.,0.);
    }
)GLSL"
