// A second copy of a skinned program for Kingsmere. Keep the version of the game, including on GLSL 150.
#pragma once
#include <cstring>
#include <string>
#include "city_shaders.h"

namespace trmod { namespace city { namespace actor {

// Use the very same block and the two lookups as the street. Nothing of the city's storage buffers or past_her.
inline bool lighting(std::string& code) {
    const auto take = [&](const char* src, const char* from, const char* through) {
        const char* a = std::strstr(src, from);
        const char* b = a ? std::strstr(a, through) : nullptr;
        if (!b) return false;
        code.append(a, b + std::strlen(through)).append("\n");
        return true;
    };
    code = "\nlayout(std140) ";
    if (!take(glsl::head,"uniform Frame {","} F;") || !take(glsl::head,"float grey()","}") ||
        !take(glsl::head,"const float S =",";")) return false;
    code +=
#include "city_front_lights.h"
    ;
    if (!take(glsl::head,"float street_power()","}") || !take(glsl::head,"vec3 lantern(","\n}") || !take(glsl::head,"float fog_edge(","}") || !take(glsl::head,"float fog_sun(","}")) return false;
    if (!take(glsl::head,"vec3 shot_light(","\n}")) return false; // GUNS
    if (!take(glsl::head,"#ifndef GUARD_LIGHT","\n#endif")) return false;
    code += "uniform sampler3D tSky;\nuniform sampler2DArrayShadow tShadow;\n";
    if (!take(glsl::surface,"float openness(","\n}") || !take(glsl::surface,"float sunlight_(","\n}")) return false;
    // The points of light of the street (city_bounce.inl) and the way its picture is developed.
    code += "uniform sampler3D tBounce[6];\n";
    if (!take(glsl::surface,"const vec3 BOX",";") || !take(glsl::surface,"vec3 sunny()","}") || !take(glsl::surface,"float faced(","\n}") ||
        !take(glsl::surface,"vec3 bounced(vec3 p, vec3 n, vec3 r","\n}") || !take(glsl::surface,"vec3 developed(","\n}")) return false;
    // Four filtered comparisons, as on the street when the governor is at work.
    const char* taps = "int taps = F.wet.w > 1.5 ? 8 : 4;";
    const auto at = code.find(taps);
    if (at != std::string::npos) code.replace(at,std::strlen(taps),"const int taps = 4;");
    code +=
#include "city_skin.inl"
R"GLSL(
uniform vec4 uCityOrigin;
uniform vec4 uCityLamp[8];      // place and reach, colour and power

vec3 rk_city_bounce(vec3 city_pos, vec3 n) {
    float open_ = openness(city_pos+n*1700.), there = 0., sees;
    vec3 old = city_fill(n.y,open_,vec3(1.),city_sky(),city_ground()), off, e = old;
    if (F.field.w > 0.) e = bounced(city_pos,n,n,there,sees,off);
    return mix(old,e,there);
}
vec3 rk_city_unit(vec3 a) { return a*inversesqrt(max(dot(a,a),1e-16)); }
vec3 rk_city_lit(vec4 d, vec3 world, vec3 eye_rel, vec3 normal) {
    if (!(uCityGlow.w > .5 && world.z > 499712.)) return d.xyz*rk_local_light(world,vec3(0.),true);
    vec3 flip = vec3(1.,-1.,1.), p = (world-uCityOrigin.xyz)*flip;
    // The game can draw before the town. Its lens has moved since the last shadow maps.
    vec3 rel = p-F.cam.xyz, v = rk_city_unit(-eye_rel*flip);
    vec3 n = rk_city_unit(normal*flip);
    if (!(dot(n,n) > .5)) n = v;
    if (dot(n,v) < 0.) n = -n;

    // Only the painted colour survives in all versions. A broad glint on warm skin, less on dark hair and hide.
    vec3 paint = d.rgb/max(d.a,.01);
    float skin = smoothstep(.02,.14,paint.r-paint.b)*smoothstep(.12,.42,paint.r);
    float hide = smoothstep(.025,.16,max(paint.r,max(paint.g,paint.b)));
    float gloss = mix(mix(.012,.018,hide),.028,skin);
    float ndl = dot(n,F.sun.xyz);
    bool room_ = uCityGlow.w > 1.5;                              // in a room: its lamps' light where she stands and the way it comes from, as on the people beside her
    vec3 light = vec3(0.), shine = vec3(0.);
    if (room_) {
        vec3 from = uCityLamp[0].xyz*flip, glow_ = uCityGlow.rgb;
        light = glow_*(max(0.,1.+dot(from,n)*1.35)+max(0.,1.-dot(from,n)*1.35)*vec3(.16,.048,.027)*skin);
        shine = glow_*length(from)*pow(max(dot(n,rk_city_unit(v+rk_city_unit(from))),0.),14.)*1.2;
    } else light = rk_city_bounce(p,n);
    light += guard_light(p,n,F.guardAt,F.guardGlow)+shot_light(p,n); // GUNS
    if (!room_ && ndl > -.15 && F.sun.w > .01) {
        vec3 sun = (F.field.w > 0. ? sunny() : city_warm(F.hour.y*(1.-.8*grey())))*(sunlight_(rel,n)*fog_sun(p)*F.sun.w);
        light += sun*mix(vec3(max(ndl,0.)),city_wrap(ndl,ndl),skin)*(1.-.85*grey());
        float h = max(dot(n,rk_city_unit(v+F.sun.xyz)),0.);
        shine += sun*max(ndl,0.)*pow(h,14.)*1.1*(1.-grey());
    }
    if (!room_ && street_power() > .01) for (int i=0;i<4;++i) {
        vec4 a = uCityLamp[2*i], c = uCityLamp[2*i+1];
        if (a.w <= 0.) break;
        vec3 ray = a.xyz-p;
        float l2 = dot(ray,ray), k = max(0.,1.-l2/(a.w*a.w));
        vec3 l = ray*inversesqrt(l2+1.);
        float e = c.a < 0. ? -c.a : c.a*smoothstep(-.25,.45,l.y)/(1.+l2/(1900.*1900.));
        vec3 lamp = lantern(c.rgb,a.xyz,c.a < 0.)*(k*k*e*street_power()*2.6)*max(dot(n,l),0.);
        light += lamp;
        shine += lamp*pow(max(dot(n,rk_city_unit(v+l)),0.),14.);
    }
    if (F.field.w > 0.) {
        // One plays her, so she must be seen: what the street leaves dark gets a little light from the lens's side and
        // of the colour there is, and by night the lamps behind her draw her edge.
        const vec3 lum = vec3(.2126,.7152,.0722);
        float had = dot(light,lum), want = (room_ ? min(.16,.035+dot(uCityGlow.rgb,lum)*.8) : mix(.86,.30,F.hour.x))-had, side = 1.-max(dot(n,v),0.);
        vec3 tint = mix(vec3(1.),light/max(had,.004),room_ ? .8 : .28);
        light += tint*(max(want,0.)*(.24+.90*pow(max(dot(n,rk_city_unit(v+vec3(0.,.75,0.)+.55*vec3(v.z,0.,-v.x))),0.),1.4)));
        if (!room_) light += vec3(1.,.80,.55)*(F.hour.z*.30*side*side*side*(.4+.6*max(n.y,0.)));
    }
    if (!room_ && F.flash.w>0. && p.x>320.*1024. && p.z<165.*1024.)
        light+=F.flash.rgb*(.2+.83*max(0.,dot(n,vec3(.86,.51,0.))));
    float spray=F.salt.x*(1.-smoothstep(720.,1170.,distance(rel,F.body[0].xyz)));
    if (F.coast[0].z>2.5) spray*=1.-smoothstep(0.,120.,rel.y-min(F.body[11].y,F.body[17].y)-760.*F.salt.x); // JOY swash
    // BODY: follow the nearest point of her skinned figure.
    if (uCityOrigin.w>0. && distance(rel,F.body_at.xyz)<F.body_at.w+60.) {
        vec3 q=rel-F.body[0].xyz;
        for(int i=1;i<30;++i) {
            vec3 off=rel-F.body[i].xyz;
            if(dot(off,off)<dot(q,q)) q=off;
        }
        q*=.057;
        vec2 st=vec2(dot(q,vec3(.81,.17,.46)),dot(q,vec3(.33,.95,-.26)));
        float k=fract(sin(dot(floor(st),vec2(81.51,23.42)))*4153.16);
        float mask=1.-smoothstep(.65,1.,length(fract(st)-.5)/(.035+.265*pow(k,8.)));
        d.rgb=mix(d.rgb,vec3(.18,.005,.004)*d.a,mask*uCityOrigin.w);
    }
    vec3 c = d.rgb*light*(1.-.24*spray)+shine*((gloss+.084*spray)*d.a);
    c+=vec3(.042,.052,.063)*d.a*spray*pow(1.-max(0.,dot(n,v)),3.);
    if (F.field.w > 0.) {
        // Developed by its brightness for the most part: colour by colour the toe takes the blue out of skin in the shade.
        float a = max(d.a,.01);
        c = c/a*F.field.w;
        float l = max(dot(c,vec3(.2126,.7152,.0722)),1e-5);
        c = mix(developed(c),min(c*(developed(vec3(l)).g/l),1.),.7)*a;
    }
    return c;
}
)GLSL";
    return true;
}

// After inject_fog. Every program declares the joints, only a skinned one reads them in main.
inline bool patch(std::string& vs, std::string& fs) {
    const auto main = vs.find("void rk_game_main(");
    const auto out = fs.find("out vec4 fragColor;");
    const std::string old = "d.xyz * rk_local_light(rk_fwp,vec3(0.),true)";
    if (main == std::string::npos || vs.find("uJoints[",main) == std::string::npos ||
        out == std::string::npos || fs.find(old,out) == std::string::npos) return false;
    std::string code;
    if (!lighting(code)) return false;
    std::string n;
    if (fs.find("in vec3 vNormal;") != std::string::npos) n = "vNormal";
    else if (fs.find("in vec4 vNormal;") != std::string::npos) n = "vNormal.xyz";
    else if (vs.find("out vec3 vNormal;") != std::string::npos) {
        code += "in vec3 vNormal;\n";
        n = "vNormal";
    } else {
        // Derivatives of eye-relative positions retain the small facets far from the level origin.
        // Round them towards an interpolated direction from the joint, without rounding a back face through the eye.
        n = "rk_city_face(rk_fp)";
        const bool joint = vs.find(" aLight;") < main && vs.find("aLight.x",main) != std::string::npos;
        const bool painted = vs.find("in vec4 aNormal;") < main || vs.find("in vec3 aNormal;") < main;
        if (joint) {
            vs.insert(main,"out vec3 rk_round;\n");
            // The model stores its normal about 127 (model.cpp). When it ends at the vertex, take it
            // through the leading bone and keep the facet where another joint has turned the surface away.
            std::string corner = "\n    int rk_j = 3*clamp(int(aLight.x+.5),0,uJoints.length()/3-1);\n";
            corner += painted ? R"GLSL(
    vec3 rk_a = aNormal.xyz;
    rk_a = rk_a*(max(max(rk_a.x,rk_a.y),rk_a.z) > 1. ? 1. : 255.)-127.;
    vec3 rk_r = vec3(dot(rk_a,uJoints[rk_j].xyz),dot(rk_a,uJoints[rk_j+1].xyz),dot(rk_a,uJoints[rk_j+2].xyz));
)GLSL" : R"GLSL(
    vec3 rk_r = rk_fp-vec3(uJoints[rk_j].w,uJoints[rk_j+1].w,uJoints[rk_j+2].w);
)GLSL";
            vs.insert(vs.rfind('}'),corner+"    rk_round = rk_r*inversesqrt(max(dot(rk_r,rk_r),1.));\n");
            code += "in vec3 rk_round;\n";
        }
        code += R"GLSL(
vec3 rk_city_face(vec3 r) {
    vec3 n = rk_city_unit(cross(dFdx(r),dFdy(r)));
    if (dot(n,r) > 0.) n = -n;
)GLSL";
        code += joint ? "    return mix(n,rk_round,.78*smoothstep(.35,.97,dot(n,rk_round)));\n}\n"
                      : "    return n-.18*rk_city_unit(r);\n}\n";
    }
    const std::string put = "rk_city_lit(d,rk_fwp,rk_fp," + n + ")";
    for (size_t a = fs.find(old,out); a != std::string::npos; a = fs.find(old,a+put.size())) fs.replace(a,old.size(),put);
    fs.insert(out,code);
    // Keep the torch but leave out the cave fill in the street.
    const auto fill = fs.find("float fill = lara_zone * 0.34;");
    const auto glow = fs.find("uniform vec4 uCityGlow;");
    if (fill < glow && glow != std::string::npos) {
        fs.erase(glow,std::strlen("uniform vec4 uCityGlow;"));
        fs.insert(fill+std::strlen("float fill = "),"wp.z > 499712. && uCityGlow.w > .5 ? 0. : ");
        fs.insert(fs.find("vec3 rk_flash_obj("),"uniform vec4 uCityGlow;\n");
    }
    return true;
}
} } }
