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
uniform vec4 mist;
uniform vec4 scene;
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
    float slope=smoothstep(.08,.4,1.-abs(n.y));
    vec3 soil=mix(vec3(.076,.135,.033),vec3(.255,.218,.094),plot*plot);
    soil=mix(soil,vec3(.17,.155,.123),slope);
    soil*=.75+.4*tuft+.16*noise(p*1.7);
    float snow=season.y*smoothstep(.06,.66,tuft*.56+noise(p*.061)*.54+.20-.55*slope);
    soil=mix(soil,vec3(.72,.78,.86),snow);
    soil=mix(soil,vec3(.025,.058,.021),hedge*.72);
    soil*=light*(1.-.25*season.z);
    float river=smoothstep(.03,.9,ground.w);
    vec3 c=mix(soil,vec3(.115,.168,.19)*(.9+.24*noise(p*vec2(.47,4.))),river);
    c*=mix(vec3(1.),vec3(.047,.078,.15),season.x);
    float air=1.-exp(-max(distanceToEye-22000.,0.)*(.000004+.000003*season.z));
    c=mix(c,mist.rgb,air*.63);
    if (season.w>.5) c=pow(max(c,vec3(0.)),vec3(1./2.2));
    fragColor=vec4(c,1.);
}
)GLSL";
struct Mesh {
    GLuint q=0, vao=0, vertices=0, indices=0;
    GLint eye=-1, projection=-1, season=-1, mist=-1, scene=-1;
    GLsizei count=0;
    bool tried=false;
    unsigned built=0;
    unsigned long long drawn=kNever;
};
Mesh mesh;
struct Corner { float x,y,z,water; };

void build_mesh(Mesh& m, const Level& l) {
    const auto xs=land::axis(-32,192), zs=land::axis(-24,464);
    const unsigned w=static_cast<unsigned>(xs.size());
    std::vector<Corner> v;
    std::vector<unsigned> idx;
    v.reserve(xs.size()*zs.size());
    idx.reserve((xs.size()-1)*(zs.size()-1)*6);
    const bool downs=l.fog_rooms.size()==253 && l.fog_rooms[200].rx==-49*1024 &&
                     l.fog_rooms[200].rz==69*1024;
    for (int z:zs) for (int x:xs) {
        auto a=land::sample(static_cast<float>(x),static_cast<float>(z));
        if (downs) {
            // Continue the edge grade into the distant hills. Clamping only
            // the columns with floors leaves a sheer wall one sector out.
            const float u=float(x), northing=float(z);
            float west=land::outside(u,northing,-48,10,1,130);
            west=land::low(west,land::outside(u,northing,-48,152,12,458));
            float north=land::outside(u,northing,-18,458,162,488);
            float d=land::low(land::low(west,north),land::outside(u,northing,72,248,162,458));
            float edge=2750.f-4350.f*land::ramp(24,48,-u)*(1.f-land::ramp(425,458,northing));
            edge-=2730.f*land::ramp(458,488,northing);
            // The coast has rolling hills along Z. It meets the town and
            // northern plateau at street height, including their corners.
            edge-=2700.f*land::ramp(80,111,u)*land::ramp(248,276,northing)*(1.f-land::ramp(420,458,northing));
            edge=land::mix(edge,5400.f,land::ramp(0.f,14.f,d)*.18f);
            a.y=land::high(a.y,land::mix(edge,a.y,land::ramp(0,58,d)));
            if (z>=248 && x>=82) {
                // Widen the headland into a gentle falloff in the distance.
                // At the playable shore the real cliff owns the last strip.
                const float offshore=land::ramp(480,620,northing);
                const float tip=150.f-offshore*(8.f+6.f*sinf(.039f*northing));
                const float tide=land::ramp(tip-8.f-42.f*offshore,tip,u);
                a.y=land::mix(a.y,7700.f,tide);
            }
        }
        // A corner belongs to four columns. Stay under all floors, including
        // basements, sloping roads, water and the lowest tier of a bridge.
        bool reserve = false;
        for (int j=z-l.z0/1024-1;j<=z-l.z0/1024;++j)
            for (int i=x-l.x0/1024-1;i<=x-l.x0/1024;++i) {
                if (i<0 || j<0 || i>=l.nx || j>=l.nz) continue;
                if (land::surfaced(i+l.x0/1024,j+l.z0/1024)) reserve=true;
                const float* f=&l.speck_floors[(static_cast<size_t>(j)*l.nx+i)*4];
                for (int k=0;k<4 && f[k]<1e7f;++k) a.y=land::high(a.y,f[k]+160.f);
            }
        if (reserve) {
            a.water=-1.f;
            a.y=land::high(a.y,3100.f);
        }
        const unsigned p=static_cast<unsigned>(v.size());
        v.push_back({float(x*1024),a.y,float(z*1024),a.water});
        if (p>=w && p%w) idx.insert(idx.end(),{p-w-1,p-w,p,p-w-1,p,p-1});
    }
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
        m.mist=g.GetUniformLocation(m.q,"mist");
        m.scene=g.GetUniformLocation(m.q,"scene");
        g.GenVertexArrays(1,&m.vao);
        g.GenBuffers(1,&m.vertices);
        g.GenBuffers(1,&m.indices);
    }
    if (!m.q || !m.vao || !m.vertices || !m.indices) return;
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
    const float mist[]={g_fog_rgb[0],g_fog_rgb[1],g_fog_rgb[2],0.f};
    g.UseProgram(m.q);
    g.ProgramUniform4fv(m.q,m.eye,4,g_fx.view);
    g.ProgramUniformMatrix4fv(m.q,m.projection,1,0,g_cam_proj);
    g.ProgramUniform4fv(m.q,m.season,1,season);
    g.ProgramUniform4fv(m.q,m.mist,1,mist);
    const float scene[]={float(g_sc.vp[0]),float(g_sc.vp[1]),copy?1.f:0.f,0.f};
    g.ProgramUniform4fv(m.q,m.scene,1,scene);
    const bool offset=g.IsEnabled(0x8037 /* GL_POLYGON_OFFSET_FILL */)!=0;
    if (offset) g.Disable(0x8037);
    g.DrawElements(GL_TRIANGLES,m.count,GL_UNSIGNED_INT,nullptr);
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
