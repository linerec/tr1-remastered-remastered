// JOY bloom. Only leaf vertices use these room fields. Depth, shade and the
// view of the sun all use the same calendar. The high tint byte comes from
// fit_x_bloom and leaves the trunk, the holds and the old green paint alone.
R"GLSL(
    if (mat == uint(size[0].z) && v_kind == 1u && v_room.z > .5) {
        uint tag = v_tint >> 24;
        bool fitted = (tag >> 4) == 13u;
        float sp = fitted ? float(tag & 15u) : v_room.z;
        float d = F.year.w, week = rnd(v_seed+41u)-.5;
        float turn = 284.+32.*week+(sp==5. ? -7. : sp==2. ? 7. : sp==9. ? 5. : 0.);
        float bud = d-11.*week;
        v_room.z = sp;
        v_room.x = sp==8. ? max(.82,F.leaf.x) :
                   smoothstep(sp==5. ? 105. : 84.,132.,bud)*(1.-smoothstep(turn+9.,turn+32.,d));
        v_room.y = sp==8. ? 0. : smoothstep(turn-16.,turn+6.,d);
        v_room.w = sp==5. ? smoothstep(79.,94.,bud)*(1.-smoothstep(120.,139.,bud)) :
                   sp==6. ? smoothstep(112.,126.,bud)*(1.-smoothstep(141.,154.,bud)) : 0.;
        if (fitted && max(v_room.x,v_room.w)<.035) {
            // A fork grows from the bottom centre of each of the four sprigs.
            v_uv = vec2(.757,.757)+.472*mod(v_uv,.5);
            mat = 51u;
            v_room.y = -6.;
        }
    }
#ifndef SHADOW
    if (mat == 35u && v_kind == 0u) {
        float d = F.year.w;
        float heat = smoothstep(199.,228.,d)*(1.-smoothstep(237.,266.,d));
        float pale = 1.-smoothstep(62.,112.,d)+smoothstep(282.,334.,d);
        float dew = pale*(1.-smoothstep(8.,11.5,F.hour.w))*(1.-F.wet.x);
        vec2 at = p.xz*.001;
        float patchy = sin(at.x+.7*sin(at.y))*cos(.67*at.y)+.4*sin(dot(at,vec2(2.3,.9)));
        v_uv.x = .66*pale+heat*smoothstep(-.6,.56,patchy);
        v_room.xyz = mix(vec3(1.10,1.12,.46),vec3(1.58,1.02,.30),heat)+dew*vec3(1.24,1.51,2.56);
        // The keeper cuts the bowling green in alternate directions.
        if (all(lessThan(abs(p.xz-vec2(295.,376.)*1024.),vec2(3100.))))
            v_room.w = .34*smoothstep(94.,144.,d)*(1.-smoothstep(236.,275.,d));
        v_ao *= 1.+.4*dew+.28*heat*v_uv.x;
    }
#endif
)GLSL"
