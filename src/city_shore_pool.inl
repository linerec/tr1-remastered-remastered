R"GLSL(
    if (uScreen.w>.105 && uScreen.w<.125) {
        // Keep the cafe clock and its sound. The ripple distorts the bucket
        // instead of painting a luminous hoop across the water.
        vec3 r=reflect(normalize(room_way(i,rel)),n);
        vec3 fill=room_knee(room_shine(i,v_q,r,.08));
        float edge=1.-abs(dot(n,normalize(room_way(i,rel))));
        if (F.was_by.w>.5) fill=mix(fill,textureLod(tWas,gl_FragCoord.xy*F.port.zw+.0013*n.xy,0.).rgb,.71);
        oColour=finish(fill+vec3(.31,.34,.36)*(.12+edge*edge)*(.15+rooms[i].o.w),rel);
        return;
    }
    if (how>=240u && how<=245u) {
        if (how==242u) discard;
        if (how<=241u) {
            oColour=finish(bead(i,v_q,rel,v_uv,how==241u),rel);
            return;
        }
        vec2 p=v_q.xz;
        float edge=.80-length(v_uv)+.18*(noise(p*8.)+.28*noise(p*31.)-.64);
        bool flow=how==245u;
        if (!flow && edge<-.036) discard;
        vec3 base=room_knee(room_air(i,v_q,vec3(0.,1.,0.)))*vec3(.17,.16,.13);
        vec2 tilt=rainRings(p,F.cam.w,.55);
        if (flow) {
            tilt+=vec2(.021*sin(14.*p.y+1.8*F.cam.w),.029*sin(21.*p.x+3.*F.cam.w));
            edge=1.;
        }
        vec3 film=roomFilm(i,v_q,rel,base,smoothstep(-.065,.074,edge),tilt,.41,0.);
        oColour=finish(immersed(i,v_q,film),rel);
        return;
    }
)GLSL"
