// Included beside the Home props, and in the offline turntable. One atlas, one buffer.
struct HookPass {
    struct Range {int first=0,count=0;} ranges[3][hook_model::Parts]{};
    GLuint vao=0,tex=0,program=0,buffer=0;
    GLint view=-1,projection=-1,part=-1,atlas=-1;
    bool tried=false,korean=false,corrected=false; // JOY rescue
#ifdef HOOK_LIVE
    home_night::Uniforms home;
    GLint key=-1, origin=-1, lamps=-1, air=-1, grid=-1, extent=-1;
    void display() {
        const float off[4]={};
        g.ProgramUniform4fv(program,key,1,off);
    }
    void carried(kit::V3 at) {
        float start[4]={}, bulbs[8][4]={};
        const bool town=town_actor::here() && city::actor_maps(start);
        if(town) {
            const float xyz[]={at.x,at.y,at.z};
            city::actor_lamps(xyz,bulbs);
            g.ProgramUniform4fv(program,origin,1,start);
            g.ProgramUniform4fv(program,lamps,8,bulbs[0]);
        }
        const bool matched=toolLight.frame==frame_id();
        float data[3][4]={{town?2.f:1.f,g_far_in,0,0}};
        memcpy(data[1],matched?toolLight.pos:g_fx.lpos,sizeof data[1]);
        memcpy(data[2],matched?toolLight.rgb:g_fx.lcol,sizeof data[2]);
        g.ProgramUniform4fv(program,key,3,data[0]);
        home_night::frame.apply(program,home,g_level.home,g_far_in);
        const float o[]={float(g_level.x0),float(g_level.y0),float(g_level.z0),0};
        const float n[]={float(g_level.nx),float(g_level.fny),float(g_level.nz),0};
        const float e[]={0,g_fog_air?1.f:0.f,0,0};
        g.ProgramUniform4fv(program,air,1,o);
        g.ProgramUniform4fv(program,grid,1,n);
        g.ProgramUniform4fv(program,extent,1,e);
    }
#endif
    bool init(){
        if(tried)return program!=0;
        tried=true;
        if(!g.GenVertexArrays || !g.GenBuffers || !g.VertexAttribPointer || !g.DrawArraysInstanced)return false;
        const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 colour;
layout(location=4) in vec3 material;
uniform vec4 rows[3],model[3];
uniform mat4 projection;
out vec3 eye,N,C,K,P;
out vec2 st;
void main(){
    mat3 rot=transpose(mat3(model[0].xyz,model[1].xyz,model[2].xyz));
    vec3 p=rot*point+vec3(model[0].w,model[1].w,model[2].w)-vec3(rows[0].w,rows[1].w,rows[2].w);
    gl_Position=projection*vec4(dot(rows[0].xyz,p),dot(rows[1].xyz,p),dot(rows[2].xyz,p),1.);
    eye=-p;N=rot*norm;C=colour;K=material;P=point;st=uv;
}
)GLSL";
        const char* fs=R"GLSL(#version 330 core
in vec3 eye,N,C,K,P;
in vec2 st;
out vec4 frag;
uniform sampler2D paper;
#ifdef LIVE
uniform vec4 equipment[3], rows[3];
#endif
void main(){
    vec3 n=normalize(N),v=normalize(eye);
    if(dot(n,v)<0.)n=-n;
    float rough=K.x, metal=K.y;
    int kind=int(K.z*255.+.5);
    vec3 r=reflect(-v,n);
    vec3 sun=normalize(vec3(-.39,-.82,.44)),warm=vec3(1.,.85,.64);
    float rim=pow(1.-clamp(dot(v,n),0.,1.),4.);
    float bar=smoothstep(.82,.99,dot(r,sun));
    float window=smoothstep(.22,.27,-r.y)*(1.-smoothstep(.77,.8,-r.y))*smoothstep(.68,.74,cos(17.*atan(r.x,r.z)));
    if(kind==2){
        float reflection=smoothstep(.52,.64,cos(9.*r.x+2.*r.y))*(.5+.5*r.y);
        float a=.04+.15*window+.41*rim+.11*bar+.11*reflection;
        frag=vec4(vec3(.39,.6,.63)+window*.4+bar*.3,a);return;
    }
    if(kind==6){frag=vec4(C,1.);return;}
    vec3 base=C;
    if(kind==9)base=texture(paper,st).rgb;
    float fine=fract(52.982*fract(dot(P,vec3(.06711,.00584,.03117))));
    float scratch=sin(dot(P,vec3(.98,1.7,2.1))+sin(P.x*2.)*.27);
    base*=1.+metal*(.058*(fine-.5)-.048*smoothstep(.93,1.,scratch));
    float key=max(0.,dot(n,sun));
    float side=smoothstep(.65,.99,dot(r,normalize(vec3(.58,-.24,-.81))));
    float gloss=pow(max(0.,dot(n,normalize(v+sun))),mix(190.,12.,rough));
    vec3 diffuse=vec3(.47,.46,.46)-.17*n.y+warm*.53*key;
    vec3 environment=warm*(bar*.69+gloss*.83)+vec3(.82,.9,1.)*(side*.64+window*.24+rim*.38);
    vec3 lit=base*diffuse*(1.-.32*metal)+(1.-rough)*mix(vec3(.32),base,metal)*environment;
    if(kind==9)lit=mix(lit,base,.33);
#ifdef LIVE
    if(equipment[0].x>.5){
        vec3 world=vec3(rows[0].w,rows[1].w,rows[2].w)-eye;
        vec3 diffuseLight, sky, ground, sparkle;
        float up=smoothstep(-.07,.18,-r.y);
        if(equipment[0].x>1.5){
            // The actor shader supplies the sky probes, street lights and sun shadow.
            vec3 flip=vec3(1.,-1.,1.), town=(world-uCityOrigin.xyz)*flip;
            vec3 nn=n*flip, rr=r*flip;
            diffuseLight=rk_city_lit(vec4(1.),world,-eye,n);
            sky=rk_city_bounce(town,vec3(0.,1.,0.));
            ground=rk_city_bounce(town,vec3(0.,-1.,0.));
            float light=F.sun.w*sunlight_(town-F.cam.xyz,nn)*(1.-grey());
            sparkle=city_warm(F.hour.y)*light*pow(max(dot(rr,F.sun.xyz),0.),mix(440.,16.,rough))*3.;
            for(int i=0;i<4;++i){
                vec4 a=uCityLamp[2*i], c=uCityLamp[2*i+1];
                if(a.w<=0.)break;
                vec3 ray=a.xyz-town;
                float d=dot(ray,ray), k=max(0.,1.-d/(a.w*a.w));
                vec3 l=rk_city_unit(ray);
                float e=c.a<0.?-c.a:c.a*smoothstep(-.25,.45,l.y)/(1.+d/(1900.*1900.));
                sparkle+=c.rgb*(k*k*e*F.hour.z*3.)*pow(max(dot(rr,l),0.),110.);
            }
            if(F.field.w>0.){
                ground=developed(ground*F.field.w);
                sky=developed(sky*F.field.w);
            }
        }else{
            vec3 ray=equipment[1].xyz+eye*equipment[1].w;
            vec3 l=ray*inversesqrt(max(dot(ray,ray),.001));
            float roof=rk_inside(world);
            vec3 engine=max(vec3(0.),equipment[2].rgb);
            vec3 ambient=rk_local_light(world,vec3(0.),true);
            vec3 lamp=ambient*engine;
            sky=ambient*mix(vec3(.19,.21,.24),vec3(.072,.06,.05),roof)+lamp*(.76-.40*roof);
            ground=sky*vec3(.24,.20,.17);
            diffuseLight=mix(ground,sky,.55-.44*n.y)+lamp*max(0.,dot(n,l))*.64;
            sparkle=lamp*(2.2*pow(max(0.,dot(r,l)),mix(340.,24.,rough))+.24*window);
        }
        // Recesses at the collars and pin seats keep a green bloom. The
        // bevels on the machined lips wear down to the brighter alloy.
        float brass=step(.7,metal)*step(.12,C.r-C.b);
        float collar=min(abs(abs(P.x)-43.),min(abs(P.x-103.),abs(abs(P.z)-17.)));
        float tarnish=brass*(1.-smoothstep(.1,2.2,collar))*(.35+.52*fine);
        float worn=brass*max(smoothstep(.82,.99,C.r),rim*.8);
        float enamel=step(.12,C.g-C.r)*(1.-step(.2,metal));
        vec3 dye=mix(base*base,vec3(.94,.66,.29),.48*worn);
        dye=mix(dye,vec3(.036,.155,.112),tarnish);
        float alloy=metal*(1.-tarnish);
        vec3 spec=mix(vec3(.046+enamel*.055),dye,alloy);
        vec3 reflected=mix(ground*.43,sky*(1.12+.48*window),up);
        reflected+=sparkle*(1.+worn);
        lit=dye*(1.-alloy)*diffuseLight+mix(spec,vec3(1.),rim)*(1.-rough*.84)*reflected;
    }
#endif
    if(kind==12){
        // Three cones on the baize, falloff towards the joinery. Light
        // falls off across the shelf, behind the turned supports.
        float x=mod(P.x+200.,400.)-200., h=830.-P.y;
        float pool=(1.-smoothstep(.45,1.15,abs(x)/(60.+.48*max(h,0.))))*
                   smoothstep(-18.,48.,h)*(1.-smoothstep(90.,550.,h));
        float weave=.93+.07*fine;
        lit=base*weave*(.48+pool*vec3(1.8,1.42,.82));
        if(P.y<540.)lit*=.76+.24*smoothstep(0.,90.,abs(x));
    }
#ifdef LIVE
    if(equipment[0].x<=.5)lit=pow(max(lit,0.),vec3(2.2));               // the case: painted for the eye, and the picture encodes it again
#endif
    frag=vec4(lit,1.);
}
)GLSL";
#ifdef HOOK_LIVE
        std::string actor;
        if(!city::actor::lighting(actor))return false;
        const std::string source=std::string("#version 330 core\n#define LIVE\nuniform vec4 uFogN;\n")
            +home_night::common+home_night::surface+actor+std::strchr(fs,'\n');
        fs=source.c_str();
#endif
        GLuint v=compile(GL_VERTEX_SHADER,vs,"Life station vertex",0);
        GLuint f=compile(GL_FRAGMENT_SHADER,fs,"Life station fragment",0);
        if(!v || !f){if(v)g.DeleteShader(v);if(f)g.DeleteShader(f);return false;}
        GLuint q=g.CreateProgram();
        g.AttachShader(q,v);g.AttachShader(q,f);g.LinkProgram(q);
        g.DeleteShader(v);g.DeleteShader(f);
        GLint ok=0;
        g.GetProgramiv(q,GL_LINK_STATUS,&ok);
        if(!ok){g.DeleteProgram(q);return false;}
#ifdef HOOK_LIVE
        GLuint(RK_API* block)(GLuint,const char*)=nullptr;
        void(RK_API* bind)(GLuint,GLuint,GLuint)=nullptr;
        if(!load(block,"glGetUniformBlockIndex") || !load(bind,"glUniformBlockBinding")){
            g.DeleteProgram(q); return false;
        }
        bind(q,block(q,"Frame"),8);
        home.locate(q);
        key=g.GetUniformLocation(q,"equipment[0]");
        origin=g.GetUniformLocation(q,"uCityOrigin");
        lamps=g.GetUniformLocation(q,"uCityLamp[0]");
        air=g.GetUniformLocation(q,"uFogO");
        grid=g.GetUniformLocation(q,"uFogN");
        extent=g.GetUniformLocation(q,"uFogE");
        const GLint units[]={50,51,73,74,75,76,77,78,kFogAirUnit};
        g.ProgramUniform1iv(q,g.GetUniformLocation(q,"tSky"),1,units);
        g.ProgramUniform1iv(q,g.GetUniformLocation(q,"tShadow"),1,units+1);
        g.ProgramUniform1iv(q,g.GetUniformLocation(q,"tBounce[0]"),6,units+2);
        g.ProgramUniform1iv(q,g.GetUniformLocation(q,"uFogAir"),1,units+8);
#endif
        program=q;
        view=g.GetUniformLocation(q,"rows");
        projection=g.GetUniformLocation(q,"projection");
        part=g.GetUniformLocation(q,"model");
        atlas=g.GetUniformLocation(q,"paper");
        std::vector<kit::Vertex> data;
        for(int lod=0;lod<3;++lod)for(int i=0;i<hook_model::Parts;++i){
            if(lod && i>=hook_model::Case){ranges[lod][i]=ranges[0][i];continue;}
            auto m=hook_model::make(hook_model::Part(i),lod);
            ranges[lod][i]={int(data.size()),int(m.i.size())};
            for(auto j:m.i)data.push_back(m.v[j]);
        }
        GLint saved=0;
        g.GetIntegerv(0x8894,&saved);
        g.GenVertexArrays(1,&vao);g.BindVertexArray(vao);
        g.GenBuffers(1,&buffer);g.BindBuffer(0x8892,buffer);
        g.BufferData(0x8892,ptrdiff_t(data.size()*sizeof(kit::Vertex)),data.data(),0x88e4);
        auto attribute=[](GLuint k,int size,GLenum type,int norm,size_t offset){
            g.EnableVertexAttribArray(k);
            g.VertexAttribPointer(k,size,type,GLboolean(norm),32,reinterpret_cast<void*>(offset));
        };
        attribute(0,3,0x1406,0,0);attribute(1,3,0x1400,1,12);attribute(2,2,0x1406,0,16);
        attribute(3,3,0x1401,1,24);attribute(4,3,0x1401,1,28);
        g.BindBuffer(0x8892,GLuint(saved));
        return true;
    }
    void piece(hook_model::Part id,const kit::Mat& m,int lod=0){
        const auto range=ranges[lod][id];
        const float rows[]={m.m[0][0],m.m[0][1],m.m[0][2],m.t.x,m.m[1][0],m.m[1][1],m.m[1][2],m.t.y,
                            m.m[2][0],m.m[2][1],m.m[2][2],m.t.z};
        g.ProgramUniform4fv(program,part,3,rows);
        g.DrawArraysInstanced(GL_TRIANGLES,range.first,range.count,1);
    }
    void tool(const kit::Mat& m,int lod,float spin,bool away,bool open){
        piece(hook_model::Body,m,lod);
        piece(hook_model::Drum,m*kit::move(hook_model::drum)*kit::rz(spin),lod);
        if(!away)piece(open?hook_model::Open:hook_model::Folded,m*kit::move(hook_model::mouth),lod);
    }
    // Caller supplies the depth test and saves the bindings.
    bool begin(const float* rows,const float* proj,bool ko,const wchar_t* pack=nullptr){
        if(!init())return false;
        const bool saved=trmod::rescue::board>=0; // JOY rescue
        if(!tex || ko!=korean || saved!=corrected){
            corrected=saved;
            if(!tex)g.GenTextures(1,&tex);
            korean=ko;
            g.BindTexture(GL_TEXTURE_2D,tex);
            const auto image=hook_model::paint(ko,pack);
            g.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,hook_model::width,hook_model::height,0,GL_RGBA,GL_UNSIGNED_BYTE,image.data());
            g.TexParameteri(GL_TEXTURE_2D,0x2801,g.GenerateMipmap?0x2703:0x2601);
            if(g.GenerateMipmap)g.GenerateMipmap(GL_TEXTURE_2D);
        }else g.BindTexture(GL_TEXTURE_2D,tex);
        g.BindVertexArray(vao);g.UseProgram(program);
#ifdef HOOK_LIVE
        display();
#endif
        const GLint unit=7;
        g.ProgramUniform1iv(program,atlas,1,&unit);
        g.ProgramUniform4fv(program,view,3,rows);
        g.ProgramUniformMatrix4fv(program,projection,1,0,proj);
        return true;
    }
    void exhibit(const kit::Mat& m,bool empty,int lod){
        piece(hook_model::Case,m);
        if(empty)piece(hook_model::Note,m);
        else tool(m*kit::move({-10,639,111}),lod,0,false,false);
    }
};
