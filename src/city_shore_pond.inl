// Home's outdoor pools keep their own HD surface. The level water map
// supplies depth and exposed sides, even where there is no engine grid.
R"GLSL(
        if (normal.y<-.87 && abs(rk_wp.z-88576.)<5632. && abs(rk_wp.x-171008.)<4096.
                && abs(rk_wp.y-5120.)<536. && uWater.z>0.) {
            vec2 uv=rk_wp.xz/434.;
            float t=uWater.w;
            float rib=sin(32.*uv.x+3.2*uv.y+1.8*sin(uv.y*2.));
            float h=(5120.-rk_wp.y)/434.+.022*rib;
            float recede=.32+.073*sin(1.012*uHomeTime.w-.72)+.095*sin(t*1.16+uv.y*.52);
            float wet=smoothstep(-.05,.09,h)*(1.-smoothstep(.0,.33,h-recede));
            rk_tint*=(1.-.25*wet)*(1.+.055*rib);
            rk_w.x=max(rk_w.x,wet*uWater.z);
        }
        if (rk_w.x>0. && normal.y<-.91 && rk_wp.z<499712. && length(pos)<19000.) {
            vec4 poolCell=rk_water_cell(rk_wp.xz);
            if (poolCell.g<.5 && poolCell.a>0. && abs(rk_wp.y-poolCell.r)<29.) {
                vec2 p=rk_wp.xz/434.;
                float t=uWater.w;
                vec2 f=fract((rk_wp.xz-uWaterO.xy)/1024.);
                int sides=int(poolCell.b+.5);
                vec4 d=vec4(f,1.-f);
                float edge=min(min((sides&1)!=0 ? d.x : 1.,(sides&2)!=0 ? d.z : 1.),
                               min((sides&4)!=0 ? d.y : 1.,(sides&8)!=0 ? d.w : 1.));
                float rip=sin(edge*139.-t*3.+1.7*sin(p.x+p.y));
                float meniscus=(1.-smoothstep(.002,.044,edge))*(.48+.46*rip);
                vec2 cell=floor(p*1.9);
                vec2 r=fract(p*1.9)-.5;
                float age=fract(t*1.67+rk_noise(vec3(cell,.7))*18.);
                float u=length(r)-age*.43;
                float rain=exp(-u*u*440.)*(1.-age)*uShowers.x*max(0.,cos(u*99.));
                vec2 wave=rk_surface_slope(rk_wp.xz);
                float shine=pow(1.-clamp(dot(normal,normalize(-pos)),0.,1.),4.);
                rk_tint*=1.-.13*meniscus;
                rk_add+=vec3(.58,.72,.75)*(.05+light)*(.18*meniscus+.26*rain+
                        .04*shine+.033*max(0.,rip)*exp(-edge*11.)+.14*min(.5,length(wave)))*uWater.y;
            }
        }
)GLSL"
