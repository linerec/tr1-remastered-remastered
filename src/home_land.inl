// Included after home_ocean.inl. Independent of ocean quality and room
// visibility. Draw before translucent surfaces, with the world's depth test.
namespace countryside {
const char* const kVs = R"GLSL(#version 430 core
layout(location=0) in vec4 corner;
uniform vec4 eye[4];
uniform mat4 projection;
out vec4 ground;
out float distanceToEye;
void main() {
    ground = corner;
    vec3 q = ground.xyz - vec3(eye[0].w, eye[1].w, eye[2].w);
    distanceToEye = length(q);
    gl_Position = projection * vec4(dot(eye[0].xyz,q),dot(eye[1].xyz,q),dot(eye[2].xyz,q),1.);
}
)GLSL";
const char* const kFs = R"GLSL(#version 430 core
in vec4 ground;
in float distanceToEye;
uniform vec4 season; // night, snow, rain, framebuffer needs encoding
uniform vec2 yearly; // how pale the turf is, hoar frost
uniform vec4 mist;         // the air's colour and the reach of the picture, as in home_distance.inl
uniform vec4 scene;        // z a depth copy is there, w how far one sees
uniform vec4 eye[4];
uniform vec4 sea;          // under water: its colour, how fast it closes in
uniform vec4 berth;        // x0 z0 x1 z1: dug out below this land
layout(binding=31) uniform sampler2D worldDepth;
out vec4 fragColor;
float hash(vec2 p) {
    vec3 a = fract(vec3(p.xyx) * vec3(.1031,.1030,.0973));
    a += dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
void main() {
    // Seen from the mountain's tunnel the land stays out of the cave beside it (stage_gate.cpp).
    vec3 at = vec3(eye[0].w, eye[1].w, eye[2].w) / vec3(1024., 256., 1024.), here = ground.xyz / 1024.;
    if (at.x > 100. && at.x < 165. && at.z > 8. && at.z < 22.5 && at.y > -90. && at.y < -55. &&
        here.x > 60. && here.x < 149.1 && here.z > -20. && here.z < 24.) discard;
    if (ground.x>berth.x && ground.z>berth.y && ground.x<berth.z && ground.z<berth.w && ground.y>5120.) discard;
    // Only fill missing rooms behind the town. Changing projected Z here
    // would move the reconstructed surface below sea level in the haze pass.
    if (ground.w<0. && scene.z>.5 &&
        texelFetch(worldDepth,ivec2(gl_FragCoord.xy-scene.xy),0).r < .9999999) discard;
    vec2 p = ground.xz / 1024.;
    vec3 n = normalize(cross(dFdx(ground.xyz),dFdy(ground.xyz)));
    if (n.y > 0.) n=-n;
    float light=.62+.55*max(0.,dot(n,normalize(vec3(-.64,-.74,.3))));
    float tuft=noise(p*.18);
    vec2 f=mat2(.034,.011,-.012,.046)*p;
    f+=vec2(noise(p*.031),noise(p*.026+18.))*.42;
    vec2 fw=clamp(fwidth(f),vec2(.002),vec2(.4));
    vec2 border=abs(fract(f)-.5);
    vec2 h=smoothstep(.466-fw,.492+fw,border);
    float hedge=max(h.x,h.y)*(1.-smoothstep(120000.,350000.,distanceToEye));
    float plot=hash(floor(f));
    float wood=smoothstep(.60,.66,noise(p*.019+7.)*.72+.28*noise(p*.11));      // hangers and copses
    float slope=smoothstep(.08,.4,1.-abs(n.y));
    float bed=smoothstep(5000.,5500.,ground.y)*step(480000.,ground.z);     // the harbour's: silt and sand, no fields
    hedge*=(1.-bed)*(1.-wood);
    wood*=1.-bed;
    vec3 soil=mix(vec3(.076,.135,.033),vec3(.255,.218,.094),plot*plot);
    soil=mix(soil,mix(vec3(.122,.130,.060),vec3(.158,.142,.086),plot),.8*yearly.x);
    soil=mix(soil,vec3(.17,.155,.123),slope);
    soil=mix(soil,mix(vec3(.105,.10,.078),vec3(.215,.195,.14),smoothstep(.3,.7,noise(p*.35)*.7+.3*noise(p*2.9))),bed);
    soil=mix(soil,mix(vec3(.030,.062,.022),vec3(.066,.055,.042),yearly.x)*(.7+.7*noise(p*.9)),wood);
    soil*=.75+.4*tuft+.16*noise(p*1.7);
    soil=mix(soil,vec3(.46,.51,.56),yearly.y*(.30+.25*tuft)*(1.-.6*slope)*(1.-.5*wood));
    float snow=season.y*smoothstep(.06,.66,tuft*.56+noise(p*.061)*.54+.20-.55*slope);
    soil=mix(soil,vec3(.72,.78,.86),snow);
    soil=mix(soil,mix(vec3(.025,.058,.021),vec3(.050,.044,.032),yearly.x),hedge*.72);
    soil*=light*(1.-.25*season.z);
    float river=smoothstep(.03,.9,ground.w);
    vec3 c=mix(soil,vec3(.115,.168,.19)*(.9+.24*noise(p*vec2(.47,4.))),river);
    c*=mix(vec3(1.),vec3(.047,.078,.15),season.x);
    // The finish takes exactly this much of exactly this colour for air and puts the sky's there (kPostFix). Any other
    // fade came out twice: the far hills stood like snow against a clear noon.
    c=mix(mist.rgb,c,exp(-distanceToEye/max(scene.w,1.))*(1.-smoothstep(.86*mist.w,.98*mist.w,distanceToEye)));
    if (sea.w>0.) c=mix(sea.rgb,c,exp(-distanceToEye*sea.w));
    if (season.w>.5) c=pow(max(c,vec3(0.)),vec3(1./2.2));
    fragColor=vec4(c,1.);
}
)GLSL";
struct Mesh {
    GLuint q=0, vao=0, vertices=0, indices=0;
    GLint eye=-1, projection=-1, season=-1, yearly=-1, mist=-1, scene=-1, berth=-1, sea=-1;
    GLsizei count=0;
    std::vector<land::Tile> tiles;
    std::vector<land::Run> runs;
    bool tried=false;
    unsigned built=0;
    unsigned long long drawn=kNever;
};
Mesh mesh;
struct Corner { float x,y,z,water; };

void build_mesh(Mesh& m, const Level& l) {
    auto xs=land::axis(-32,192), zs=land::axis(-24,464);
    // Kingsmere brings its own ground (city_gl.cpp): a hole with straight edges, and hills that come down to them.
    const bool town=l.fog_rooms.size()==::tr1::HOME_ROOMS && city::ready();
    if (town) {
        auto edge=[](std::vector<int>& v,std::initializer_list<int> at) {
            v.insert(v.end(),at);
            std::sort(v.begin(),v.end());
            v.erase(std::unique(v.begin(),v.end()),v.end());
        };
        edge(xs,{city::kX,city::kX+16,city::kX+city::kSide-16,city::kX+city::kSide});
        edge(zs,{city::kZ,city::kZ+16,city::kZ+city::kSide-16,city::kZ+city::kSide});
    }
    const unsigned w=static_cast<unsigned>(xs.size());
    std::vector<Corner> v;
    std::vector<unsigned> idx;
    v.reserve(xs.size()*zs.size());
    const country::Field& field=country::field();
    for (int z:zs) for (int x:xs) {
        auto a=land::sample(static_cast<float>(x),static_cast<float>(z),&field);
        if (town && z>=city::kZ) {
            const float d=land::outside(float(x),float(z),float(city::kX),float(city::kZ),float(city::kX+city::kSide),float(city::kZ+city::kSide));
            const float rim=2560.f-city::height((std::min)((std::max)(float(x),float(city::kX)),float(city::kX+city::kSide))*1024.f,
                                               (std::min)(float(z),float(city::kZ+city::kSide))*1024.f);
            if (x<150 || a.y<5400.f) a.y=land::mix(rim+40.f,a.y,land::ramp(0.f,54.f,d));
            if (d<=0.f && x>city::kX && x<city::kX+city::kSide && z>city::kZ && z<city::kZ+city::kSide) { a.y=7800.f; a.water=-1.f; }
        }
        // A corner belongs to four columns. Stay under all floors, including
        // basements, sloping roads, water and the lowest tier of a bridge.
        for (int j=z-l.z0/1024-1;j<=z-l.z0/1024;++j)
            for (int i=x-l.x0/1024-1;i<=x-l.x0/1024;++i) {
                if (i<0 || j<0 || i>=l.nx || j>=l.nz) continue;
                const float* f=&l.speck_floors[(static_cast<size_t>(j)*l.nx+i)*4];
                for (int k=0;k<4 && f[k]<1e7f;++k) a.y=land::high(a.y,f[k]+160.f);
            }
        v.push_back({float(x*1024),a.y,float(z*1024),a.water});
    }
    land::tiles(w,static_cast<unsigned>(zs.size()),24,[&](unsigned i,float* q) { q[0]=v[i].x; q[1]=v[i].y; q[2]=v[i].z; },idx,m.tiles);
    g.BindBuffer(0x8892,m.vertices);
    g.BufferData(0x8892,static_cast<ptrdiff_t>(v.size()*sizeof(Corner)),v.data(),0x88E4);
    g.VertexAttribPointer(0,4,GL_FLOAT,0,sizeof(Corner),nullptr);
    g.EnableVertexAttribArray(0);
    g.BindBuffer(0x8893,m.indices);
    g.BufferData(0x8893,static_cast<ptrdiff_t>(idx.size()*sizeof(unsigned)),idx.data(),0x88E4);
    m.count=static_cast<GLsizei>(idx.size());
    m.built=g_land_level;
    log("rock: country ground %u x %u, %d triangles",w,static_cast<unsigned>(zs.size()),m.count/3);
}

void draw(unsigned long long frame) {
    auto& m=mesh;
    const Level& l=g_level;
    if (m.drawn==frame || !l.ok || l.number!=0 || l.sea_draws.empty() || g_cam_frame!=frame ||
        !g.VertexAttribPointer || !g.GenBuffers || !g.GenVertexArrays || !g.ProgramUniformMatrix4fv ||
        l.speck_floors.empty() || l.speck_floors.size()!=static_cast<size_t>(l.nx)*l.nz*4) return;
    m.drawn=frame;
    if (!m.tried) {
        m.tried=true;
        const std::string vs=kVs, fs=kFs;
        const StageSrc stages[]={{GL_VERTEX_SHADER,&vs},{GL_FRAGMENT_SHADER,&fs}};
        m.q=ocean::link(stages,2,"country ground");
        if (!m.q) return;
        m.eye=g.GetUniformLocation(m.q,"eye[0]");
        m.projection=g.GetUniformLocation(m.q,"projection");
        m.season=g.GetUniformLocation(m.q,"season");
        m.yearly=g.GetUniformLocation(m.q,"yearly");
        m.mist=g.GetUniformLocation(m.q,"mist");
        m.scene=g.GetUniformLocation(m.q,"scene");
        m.berth=g.GetUniformLocation(m.q,"berth");
        m.sea=g.GetUniformLocation(m.q,"sea");
        g.GenVertexArrays(1,&m.vao);
        g.GenBuffers(1,&m.vertices);
        g.GenBuffers(1,&m.indices);
    }
    if (!m.q || !m.vao || !m.vertices || !m.indices) return;
    city_pass::open();   // the hills keep out of the city: it has to be there first
    // The first transparent draw may be inside one room's portal.
    // Draw all landscape geometry under the same full-view depth test.
    const bool cut=g.IsEnabled(GL_SCISSOR_TEST_)!=0, masked=g.IsEnabled(GL_STENCIL_TEST_)!=0;
    if (cut) g.Disable(GL_SCISSOR_TEST_);
    if (masked) g.Disable(GL_STENCIL_TEST_);
    // Reuse the ocean's depth copy and reserved texture unit. Never read
    // pixels back to the CPU. Without a copy, rely on the real floor depth.
    const bool copy=ocean::active(frame) && scene_copy();
    GLint active=0, binding=0;
    if (copy) {
        g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
        g.ActiveTexture(GL_TEXTURE0+ocean::kDepUnit);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&binding);
        g.BindTexture(GL_TEXTURE_2D,g_sc.dep);
    }
    distance_view::draw(frame,copy);
    GLint prog=0, vao=0;
    g.GetIntegerv(0x8B8D,&prog);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&vao);
    g.BindVertexArray(m.vao);
    if (!m.count || m.built!=g_land_level) {
        GLint buf=0;
        g.GetIntegerv(0x8894,&buf);
        build_mesh(m,l);
        g.BindBuffer(0x8892,static_cast<GLuint>(buf));
    }
    const bool blend=st().blend,cull=st().cull,write=st().depth_write;
    const bool depth=g.IsEnabled(GL_DEPTH_TEST_)!=0;
    if (blend) st_enable(GL_BLEND,false);
    if (cull) st_enable(GL_CULL_FACE,false);
    if (!write) st_depth_mask(true);
    if (!depth) g.Enable(GL_DEPTH_TEST_);
    const auto& light=home_night::frame;
    const float season[]={home_night::light.night,light.cover,light.rain.rate,g.IsEnabled(GL_FRAMEBUFFER_SRGB_)?0.f:1.f};
    float mist[]={0.f,0.f,0.f,g_far_reach};
    distance_view::air(mist);
    g.UseProgram(m.q);
    g.ProgramUniform4fv(m.q,m.eye,4,g_fx.view);
    g.ProgramUniformMatrix4fv(m.q,m.projection,1,0,g_cam_proj);
    g.ProgramUniform4fv(m.q,m.season,1,season);
    const float yearly[]={country::pale(year::today()),country::frost(year::today(),year::hour(),weather::wet(),light.cover)};
    g.ProgramUniform2fv(m.q,m.yearly,1,yearly);
    g.ProgramUniform4fv(m.q,m.mist,1,mist);
    const float scene[]={float(g_sc.vp[0]),float(g_sc.vp[1]),copy?1.f:0.f,g_far_real[0]};
    g.ProgramUniform4fv(m.q,m.scene,1,scene);
    float berth[4]={};
    city::hold(berth,true);
    g.ProgramUniform4fv(m.q,m.berth,1,berth);
    const float day=1.f-.94f*home_night::light.night;
    const bool under=city::sunk(g_fx.view[3],g_fx.view[7],g_fx.view[11]);
    const float sea[]={.030f*day,.082f*day,.070f*day,under?1.f/(3.6f*1024.f):0.f};       // as in city_pass
    g.ProgramUniform4fv(m.q,m.sea,1,sea);
    const bool offset=g.IsEnabled(0x8037 /* GL_POLYGON_OFFSET_FILL */)!=0;
    if (offset) g.Disable(0x8037);
    if (card::trial & 32) g.DrawElements(GL_TRIANGLES,m.count,GL_UNSIGNED_INT,nullptr);
    else {
        land::seen(m.tiles,g_fx.view,g_cam_proj,m.runs);
        for (const auto& r:m.runs) g.DrawElements(GL_TRIANGLES,static_cast<GLsizei>(r.count),GL_UNSIGNED_INT,reinterpret_cast<const void*>(size_t(r.first)*4));
    }
    if (offset) g.Enable(0x8037);
    if (copy) {
        g.BindTexture(GL_TEXTURE_2D,static_cast<GLuint>(binding));
        g.ActiveTexture(static_cast<GLenum>(active));
    }
    if (!depth) g.Disable(GL_DEPTH_TEST_);
    if (!write) st_depth_mask(false);
    if (cull) st_enable(GL_CULL_FACE,true);
    if (blend) st_enable(GL_BLEND,true);
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    if (cut) g.Enable(GL_SCISSOR_TEST_);
    if (masked) g.Enable(GL_STENCIL_TEST_);
}
} // namespace countryside
