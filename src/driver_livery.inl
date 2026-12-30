R"GLSL(
// Vehicle paint, entirely in body space. Layer numbers match cars_signs.py.
// The source rows run downwards. Looking along local +z, +x is on the left.
layout(binding=84) uniform sampler2DArray tFleet;
bool panel(vec2 uv) { return all(lessThan(abs(uv-.5),vec2(.5))); }
vec3 stripPaint() {
    vec2 uv = .5+vec2(-sign(v_tex.x)*(v_tex.z+65.)/1930.,(1053.-v_tex.y)/246.);
    int layer = int(v_tint>>24)-129;
    if (layer < 28 || layer > 37) layer = 28+int(hash(v_seed)%10u);
    return texture(tFleet,vec3(clamp(uv,.001,.999)*vec2(1.,171./512.),layer)).rgb;
}
void fleetPaint(inout Surf s) {
    int model = int(-v_room.y);
    int design = int(v_tint>>24)-128;
    vec3 p = v_tex;
    float x = abs(p.x), y = p.y, z = p.z;
    if (model == 4) {
        if (x > 528. && abs(z+65.) < 965. && abs(y-1053.) < 123.) s.c = stripPaint();
        return;
    }
    bool box = model == 3, cab = model == 5, smallVan = model == 1;
    bool heavy = box || model == 7;
    bool side = x > (heavy ? 503. : smallVan ? 298. : cab ? 340. : 354.);
    float back = model == 6 ? -760. : box ? -1451. : smallVan ? -832. : cab ? -895. : -1095.;
    bool rear = z < back;
    if (cab && design >= 39 && design <= 41 && (v_tint & 0x00e0e0e0u) == 0u) {
        // The rear door is narrower than the workshop's square. Keep the
        // licence on the black panel, below the window and above the sill.
        vec2 door = .5+vec2(-sign(p.x)*(z+245.)/308.,(design == 41 ? (254.-y)/239. : (281.-y)/273.));
        if (side && panel(door)) {
            vec3 ink = texture(tFleet,vec3(door*vec2(.5,1.),design-1)).rgb;
            // On the ordinary cab the small cream number is painted
            // directly onto the door. Preserve its original black lacquer.
            s.c = design == 41 ? mix(s.c,ink,smoothstep(.026,.09,ink.r)) : ink;
        }
        if (rear && abs(p.x+191.) < 62. && abs(y-295.) < 31.) {
            vec2 plateUV = .5+vec2(-(p.x+191.)/144.,(295.-y)/144.);
            // Use the crest alone on a cab with another licence number.
            if (design != 39) {
                if (abs(p.x+191.) > 30.) return;
                plateUV.x = .202+(plateUV.x-.5)*.49;
            }
            s.c = texture(tFleet,vec3(plateUV*vec2(.5,1.),38.)).rgb;
        }
    }
    if ((box && design >= 21 && design <= 28) || (model <= 2 && design >= 1 && design <= 20)) {
        int layer = design-1, sheet = 43+layer/8;
        vec2 corner = vec2(layer%2,(layer/2)%4)*vec2(.5,.25);
        s.c = textureLod(tFleet,vec3(corner+vec2(.01,.015),sheet),0.).rgb;
        vec2 uv = .5+vec2(-sign(p.x)*(z+(box ? 475. : smallVan ? 487. : 536.))/(box ? 1884. : smallVan ? 611. : 1016.),
                            ((box ? 915. : smallVan ? 571. : 696.)-y)/(box ? 628. : smallVan ? 293. : 483.));
        if (side && panel(uv)) {
            if (box) uv.y *= 341./512.;
            s.c = texture(tFleet,vec3(uv,layer)).rgb;
        }
        bool over = box ? z > 645. && z < 1040. : smallVan ? z > -219. && z < -64. : z > 443. && z < 645.;
        if (rear || over) {
            float mid = rear ? (box ? 1221. : smallVan ? 391. : 550.) : (box ? 1190. : smallVan ? 685. : 867.);
            vec2 badge = .5+vec2((rear ? -p.x : p.x)/(box ? 716. : smallVan ? 398. : 525.),
                                  (mid-y)/(box ? 133. : smallVan ? 62. : 84.));
            if (panel(badge)) s.c = texture(tFleet,vec3(corner+badge*vec2(.5,.25),sheet)).rgb;
        }
    }
    float winter = 1.-smoothstep(45.,119.,min(F.year.w,366.-F.year.w));
    float much = (.29+.26*winter+.29*F.wet.y)*(.67+.46*rnd(v_seed+20u))*(cab ? .085 : heavy ? 1.42 : model == 6 ? .65 : 1.);
    if (rear && design == 48 && model == 2) {
        vec2 uv = .5+vec2(-(p.x+184.)/276.,(446.-y)/275.);
        // Continue the unmarked lower film across both doors. Fade
        // into warm grey spray at the hinges rather than ending in a box.
        vec2 mud = clamp(uv,.002,.998);
        vec4 dirt = texture(tFleet,vec3(mud*vec2(.5,1.),42.));
        // Unwritten upper spray and bottom edge of this same sheet.
        float top = clamp((579.-y)*.00142,.001,.179);
        vec4 plain = texture(tFleet,vec3(.243-p.x/1700.,top,42.));
        float grain = noise(p.xy*.24);
        float film = smoothstep(0.,.045,min(uv.x,1.-uv.x))*smoothstep(0.,.10,1.-uv.y);
        plain.rgb *= .73+.54*grain;
        plain.a = max(plain.a,smoothstep(0.,.18,top)*(.68+.23*grain));
        dirt = mix(plain,dirt,film);
        float cover = dirt.a*.94*(1.-smoothstep(314.,370.,x));
        s.c = mix(s.c,dirt.rgb,cover);
        s.rough += cover*.4;
    } else if ((side || rear) && y < (box && z < 520. ? 890. : 560.)) {
        float wide = heavy ? 2780. : smallVan ? 1740. : 2190.;
        float u = .5+(z+60.)/wide;
        float v = (y-(box && z < 520. ? 400. : 100.))/(box ? 578. : 477.);
        vec4 dirt = texture(tFleet,vec3(clamp(vec2(u,1.-v),.002,.998),41.));
        if (z < back+95.) {
            float tail = .5-p.x/(box ? 1050. : 855.);
            vec4 spray = texture(tFleet,vec3(clamp(vec2(tail,1.-v),.002,.998),41.));
            dirt = mix(dirt,spray,1.-smoothstep(back-18.,back+95.,z));
        }
        float arch = abs(abs(z)-(heavy ? 796. : smallVan ? 584. : 652.));
        float opacity = min(.94,dirt.a*much*(1.+.6*(1.-smoothstep(70.,263.,arch))));
        s.c = mix(s.c,dirt.rgb,opacity);
        s.rough = mix(s.rough,.71,opacity);
    }
}
)GLSL"
