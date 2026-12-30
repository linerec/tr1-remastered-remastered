// Ground and small open water. The tide mark belongs to the material of
// the stones, so the receding sheet uncovers their own colour and grain.
R"GLSL(
float groundPool(vec4 grit,float hollow,float flood,float ao,float wet) {
    // Break the shoreline of each depression with the finer stain field.
    float lip=hollow-1.+flood+.25*(.72-ao)+.24*(grit.g-.5)-.08*grit.r;
    return smoothstep(-.05,.28,lip)*smoothstep(.4,.82,wet)*.84;
}
void roadFinish(uint m,vec3 p,vec2 uv,vec3 rel,inout Surf s) {
    if (m==34u) {
        float edge=abs(fract(uv.x*2.+.5)-.5);
        float grain=noise(p.xz*.049+p.yy*.03);
        float joint=(1.-smoothstep(.004,.021,edge))*step(-.5,uv.y);
        float face=1.-smoothstep(.016,.09,abs(uv.y));
        float chips=smoothstep(.62,.92,grain)*face;
        float rubber=smoothstep(.62,.91,noise(p.xz*.0042))*(.48+.52*grain)*face;
        vec3 tone=uv.y>1. ? vec3(.84,.82,.76) : vec3(.72,.725,.71);
        s.c=mix(s.c,vec3(dot(s.c,vec3(.31,.55,.14))),.82)*tone;
        s.c*=(.79+.42*grain)*(1.-joint*.74)*(1.-.58*rubber-.32*chips);
        s.rough=.86-.22*rubber;
        s.ao*=1.-.26*chips;
    } else if (m==39u) {
        // Thermoplastic, years old: dulled by grit, chipped flecks down to tar, yellow a muted cadmium (#B29434), zebra scuffed by tyres.
        float wear=noise(p.xz*.093)+.36*noise(p.xz*.013);
        bool yel=s.c.r>2.4*s.c.b;
        if (yel) s.c=vec3(.445,.296,.034)*.90;
        s.c*=.60+.21*smoothstep(.26,.76,wear);
        float cn=.46*noise(p.xz*.23)+.30*noise(p.xz*.87+vec2(4.,9.))+.24*noise(p.xz*.021+vec2(1.,7.));
        float scuff=yel ? 0. : smoothstep(.48,.78,noise(p.xz*.012+vec2(3.,7.)))*(.55+.45*noise(p.xz*.075+vec2(8.,2.)));
        s.c=mix(s.c,s.c*vec3(.50,.51,.53),.48*scuff);
        float chip=smoothstep(.65,.76,cn+.09*scuff);
        s.c=mix(s.c,vec3(.078,.081,.086),chip);
        s.rough=mix(.82,.94,chip);
    } else if (m==29u) {
        float grit=noise(p.xz*.009);
        float grit_w=fwidth(uv.x);
        if (uv.y>1. || uv.y < -1.01) {
            // The same surfacing cut across the underlying road and both lanes.
            float joint=(1.-smoothstep(.006,.014+grit_w,abs(uv.x)))*min(1.,.026/max(.001,grit_w));
            float age=1.-smoothstep(-.01,.01,uv.x);
            s.c*=(1.-.22*age)*(1.-.56*joint);
            s.rough=mix(s.rough,.27,joint);
        }
        if (uv.y>1.) {
            // Tyre centres 1.54 m apart. The paired rubber streaks are heaviest
            // in the last few metres before a stop or a give-way line.
            float stop=clamp((1.-v_ao)*10.625,0.,1.);
            float a=abs(uv.y-2.+.054*(grit-.5));
            float d=abs(a-.56), track=1.-smoothstep(.055,.38,d);
            float oil=1.-smoothstep(.04,.42,a);
            float rubber=(1.-smoothstep(.05,.125,d))*stop*(.42+.58*grit);
            s.c*=(1.+.28*track-.24*oil)*(1.-.52*rubber);
            s.rough*=1.-.17*track-.11*oil;
        } else if (uv.y > -1.01) {
            float e=max(abs(uv.x),abs(uv.y));
            float band=smoothstep(.88,.98,e+.057*grit);
            s.c*=mix(.72+.12*grit,.27,band);
            s.rough=mix(.78,.24,band);
        } else if (uv.y > -7.5) {
            float sand=1.-smoothstep(.22,.85,(uv.y+7.3)/.53);
            s.c=mix(s.c,vec3(.175,.144,.103),sand*(.13+.41*grit));
        }
    } else if (m==45u && uv.y > -7.1) {
        if (uv.x>3.) {
            if (uv.x>5.) {
                s.c=vec3(.82,.31,.008);
                s.emit=vec3(1.,.39,.007)*(.08+2.6*step(.5,fract(F.cam.w*1.33)));
            } else {
                float stripe=step(.5,fract((uv.y-.2)*.61))*step(.25,uv.y)*step(uv.y,4.74);
                s.c=vec3(.014+.6*stripe);
            }
            s.metal=.07;
            return;
        }
        vec2 a=vec2(uv.x,mod(uv.y+7.,2.)-1.);
        float r=length(a), edge=max(abs(a.x),abs(a.y));
        float grain=noise(p.xz*.124);
        vec3 iron=vec3(.071,.06,.052)*(.63+.54*grain);
        float slot=0.;
        if (uv.y < -5.) {
            slot=(1.-smoothstep(.19,.26,abs(fract(a.x*4.+.5)-.5)))*step(.075,abs(a.y))*step(edge,.78);
        } else if (uv.y < -3.) {
            float ridge=step(.35,abs(fract((a.x+a.y)*8.)-.5))+step(.35,abs(fract((a.x-a.y)*8.)-.5));
            iron*=1.+.34*ridge*step(r,.74);
            slot=step(.78,r)*step(r,.85)+step(abs(abs(a.x)-.56),.054)*step(abs(a.y),.11);
        } else {
            slot=step(.43,r)*step(edge,.88)*step(.19,abs(fract(a.x*7.)-.5))*step(.057,abs(a.y));
            if (r<.43) iron=vec3(.052,.031,.013)*(.52+grain);
        }
        float recess=smoothstep(.83,.95,edge);
        s.c=iron*(1.-.89*max(slot,recess));
        s.ao*=1.-.32*recess;
        s.metal=.38*(1.-slot);
        s.rough=.68;
    } else if (m==31u && uv.y>-3.2) {
        // Blister slabs, two by two of 40 cm: red at lights, buff at a zebra. Low flat domes worn pale on top.
        vec2 a=vec2(uv.x,mod(uv.y+7.,2.)-1.);
        vec3 clay=uv.y>-1. ? vec3(.285,.118,.084) : vec3(.42,.345,.235);
        float grain=noise(p.xz*.21), slab=noise(floor(a+4.)*7.3+floor(p.xz*.0029));
        vec2 e=abs(fract(a+.5)-.5), f=fract(a*6.)-.5;
        float r=length(f), sharp=clamp(1.4-2.2*fwidth(a.x*6.),0.,1.);
        float dome=1.-smoothstep(.19,.27,r), foot=smoothstep(.19,.25,r)*(1.-smoothstep(.29,.42,r));
        s.c=clay*(.76+.24*grain+.13*(slab-.5));
        s.c*=1.+sharp*(.21*dome*(.6+.6*grain)-.34*foot);
        s.c*=1.-.62*(1.-smoothstep(.006,.022,min(e.x,e.y)));
        s.rough=.86-.09*dome*sharp;
    } else if (m==31u || m==32u || m==33u) {
        s.c*=.95+.08*noise(p.xz*.00076);
        if (m==32u && v_ao<.8) {
            float grit=noise(p.xz*.081);
            float across=uv.y+6.;
            float gutter=1.-smoothstep(.015,.17,across);
            float bed=1.-smoothstep(.004,.015,abs(across-.13));
            s.c*=(.60+.35*grit)*(1.-.46*bed-.38*gutter);
            s.c=mix(s.c,vec3(.115,.082,.047),.33*grit*gutter);
            float season=smoothstep(245.,284.,F.year.w)*(1.-smoothstep(335.,365.,F.year.w));
            if (dot(rel,rel)<81000000.) {
                vec2 cell=p.xz*.013;
                vec2 f=fract(cell)-.5;
                float leaf=noise(floor(cell)*3.42);
                f.x+=f.y*(2.*leaf-1.);
                float blade=(1.-smoothstep(.28,.32,length(f*vec2(1.9,1.))))*step(.73,leaf);
                s.c=mix(s.c,vec3(.27,.109,.022)*leaf,(.55+.45*season)*blade);
            }
        }
    }
}
vec2 rainRings(vec2 p,float t,float rate) {
    vec2 cell=floor(p*1.71), f=fract(p*1.71);
    uint k=hash(uint(int(cell.x))*7919u ^ uint(int(cell.y))*104729u);
    float a=fract(t*(.93+.42*rnd(k))+rnd(k+1u));
    vec2 d=(f-.31-.38*vec2(rnd(k+2u),rnd(k+3u)))*.585;
    float r=length(d), u=r-.18*a;
    return d*(.044*sin(246.*u)*exp(-u*u*1350.)*(1.-a)*rate/max(r,.006));
}
// Stranded ribbons of kelp and bits of bark. Cells choose their own
// heading, length, offset, and whether anything was left there at all.
void strand(vec2 p,float h,float coarse,inout Surf s) {
    if (abs(h-.78)>.33) return;
    vec2 a=p*vec2(1.7,.93);
    uint k=hash(uint(int(a.x))*1453u ^ uint(int(a.y))*7757u);
    vec2 q=(fract(a)-.5)*vec2(.59,1.075);
    q.x+=.23*(rnd(k)-.5);
    q.y+=.19*(rnd(k+19u)-.5);
    float tilt=1.32*(rnd(k+2u)-.5);
    q.x+=q.y*tilt;
    bool wood=rnd(k+3u)>.79;
    float seed=rnd(k+4u);
    q.x+=wood ? .014*sin(q.y*12.+seed) : .021*sin(q.y*9.+seed*7.)+.006*sin(31.*q.y);
    float x=abs(q.x), y=abs(q.y);
    float width=(wood ? .031 : .022)*(.63+seed)*(1.-y);
    float d=max(y-.07-.33*seed,x-width);
    if (!wood) d=min(d,max(y-.24,max(abs(x-.022)-.018,abs(fract(q.y*24.+q.x*6.)-.5)*.03-.008)));
    float mask=(1.-smoothstep(.08,.28,abs(h-.77)))*smoothstep(.52,.80,seed)*coarse*(wood ? 1. : .62);
    s.c*=1.-.55*mask*(1.-smoothstep(.0,.032,d));
    vec3 bark=wood ? vec3(.31,.21,.12)*(.78+.22*sin(724.*q.x+q.y*12.)) : vec3(.105,.098,.052);
    s.c=mix(s.c,bark,mask*(1.-smoothstep(-.009,wood ? .004 : .012,d))*(1.-.45*x/max(.003,width)));
}
void lowWater(vec3 p,vec3 rel,vec3 flat_n,inout Surf s) {
    float h=(p.y+2560.)/434.;
    if (h<-2.9 || h>1.49 || F.coast[0].z<.5 || p.z<0.) return;
    vec2 u=p.xz/434.;
    vec4 c=shoreAt(u);
    if (c.x< -13. || (c.x>15. && c.w>3. && abs(c.z)<.05 && v_kind!=4u)) return;
    float t=F.cam.w, fine=1.-smoothstep(9500.,44000.,length(rel));
    float rough=noise(u*2.74)+.39*noise(u*16.31)-.69;
    float level=h+.115*rough;
    if (abs(c.z)>.36 && flat_n.y>.73 && (v_mat==36u || v_mat==62u)) {
        vec4 w=shoreWave(u,c,t);
        float tide=F.coast[0].y;
        float waterline=shoreLift(w,tide);
        float wet=1.-smoothstep(.27,.92,level-F.ebb.x-.086*sin(.13*t+u.y*.09));
        float age=1.-smoothstep(.03,.45,level-tide-.16*w.x);
        float film=1.-smoothstep(-.034,.038,level-waterline);
        float exposed=smoothstep(-.12,.028,level-waterline);
        if (c.z>0.) {
            // The smaller gravel collects below the berm. Crossfade a second
            // grade of the same stone without stretching it up the slope.
            float big=smoothstep(.22,1.22,level)*fine;
            if (big>.01 && F.count.w!=0u && material[36].a.x>=0.) {
                Mat m=material[36];
                vec2 uv=mat2(.45,-.29,.29,.45)*p.xz*m.a.y;
                s.c=mix(s.c,texture(tColour,vec3(uv,m.a.x)).rgb*m.b.rgb,big*.86);
            }
        } else {
            float rib=sin(u.x*36.+noise(u*1.6)*6.+u.y*3.1);
            s.c*=1.+rib*.13*fine;
            s.n.x+=rib*.11*fine;
            film=max(film,.86*age*smoothstep(.05,.84,rib));
        }
        film*=exposed;
        strand(u,level,fine,s);
        s.c*=1.-.44*wet-.14*age;
        s.rough=mix(mix(s.rough,.24,wet),.048,film);
        s.n=normalize(mix(s.n,vec3(.016*rough,1.,.023*sin(u.y*12.+t)),film*.92));
        float front=1.-smoothstep(.003,.056,abs(level-waterline));
        float advancing=smoothstep(.27,.81,w.y)*smoothstep(.04,.54,w.x);
        float froth=front*smoothstep(.39,.81,noise(u*9.1-t*.23)+rough*.38)*advancing*.43;
        s.c=mix(s.c,vec3(.68,.72,.69),froth);
        s.emit+=heavens(reflect(normalize(rel),s.n))*(.095*film+.016*age*exposed);
    } else if (c.x> -1.1) {
        float wave=.095*sin(t*2.83+dot(u,vec2(.73,1.21)));
        float wet=1.-smoothstep(.13,.68,level-max(F.ebb.x,-.2)-wave-.17*rough);
        float weed=wet*smoothstep(.02,.53,rough+.24*noise(vec2(u.x+u.y,h*.19)*29.));
        s.c=mix(s.c*(1.-.42*wet),vec3(.048,.072,.022),weed*.79);
        s.rough=mix(s.rough,.17,wet);
        // At the mortar the water follows the face in height as well
        // as along it. A few beads jump clear of the broken line.
        vec2 at=vec2(dot(u,vec2(.83,1.09)),h);
        float bead=noise(at*vec2(54.,36.)+vec2(t*.8,t*4.));
        float slap=.5+.5*cos(t*2.83+dot(u,vec2(.73,1.21)));
        float top=.032+.105*slap+.064*rough+.061*(bead-.5);
        float lace=1.-smoothstep(.004,.044,abs(h-top));
        float spray=smoothstep(.73,.95,bead)*(1.-smoothstep(.025,.21,abs(h-top)));
        s.c+=vec3(.23,.27,.26)*fine*(.61*spray+lace*(.22+.6*slap)*smoothstep(.32,.64,bead));
    }
}
)GLSL"
