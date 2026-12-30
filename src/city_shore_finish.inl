R"GLSL(
    bool pipe=rooms[i].a.w==-2., gate=rooms[i].a.w==-4.;
    if (pipe && v_q.y<-.2 && v_q.y> -2.8) {
        vec2 d=v_q.xz+vec2(3.16,6.18);
        if (d.x>.13 && d.x<.26) {
            float y=v_q.y, t=F.cam.w;
            float x=d.y+.013*sin(y*17.+.18*t)+.008*sin(y*31.-.41*t);
            float wet=smoothstep(-.29,.02,-y-.47)*(.49+.51*smoothstep(-.5,.5,sin(y*11.+t*2.)));
            float stripe=wet*(1.-smoothstep(.019,.080,abs(x)));
            float line=1.-smoothstep(.002,.011,abs(x-.012));
            float bead=pow(.5+.5*sin(y*23.+6.*t+sin(y*11.)),6.);
            colour*=1.-.46*stripe;
            colour+=vec3(.23,.26,.25)*(.15+rooms[i].o.w)*line*wet*(.17+bead);
        }
    }
    if (n.y>.95) {
        if ((pipe && abs(v_q.y+2.82)<.009 && distance(v_q.xz,vec2(-2.72,-6.09))<1.51) ||
            (gate && abs(v_q.y+.82)<.009 && abs(v_q.z+6.335)<.8))
            colour=dampFloor(i,v_q,rel,colour,0.,pipe,gate);
        uint paint=v_tint&0xffffffu;
        bool pail=copy && paint==0x585446u && abs(v_own.y-58.59)<1.;
        bool dish=copy && paint==0xbac4c4u && abs(v_own.y-16.49)<1.;
        bool cooler=copy && paint==0xdcccaau && abs(v_own.y-520.8)<1.;
        bool loose=uScreen.w>.125 && uScreen.w<.135;
        bool floorPool=(service==0x3000u || (much>.4 && !copy && !lit_)) && s.rough<.25;
        if (floorPool || pail || dish || cooler || loose) {
            float f=floorPool ? 1.-smoothstep(.065,.25,s.rough) : .82;
            vec2 slope=floorPool ? rainRings(v_q.xz,F.cam.w,.71) :
                .009*sin(v_own.xz*.17+F.cam.w*(loose ? 4.1 : .6));
            colour=roomFilm(i,v_q,rel,colour,f,slope,.39,0.);
        }
    }
)GLSL"
