// Included by rock.cpp. Use the main scene's camera and depth attachment
// before post processing, alongside the other instanced geometry.
#include "inn_link.inl"
struct PropPass {
    unsigned long long done=kNever;
    GLuint program=0,vao=0;
    GLint view=-1,proj=-1,parts=-1,feed=-1,signal=-1;
    int uploaded=-1;
    GLuint setVao=0,setBuffer=0,grips=0;
    // The same line fitted against the triangles in Blender is transformed
    // by the left hand palette. Only slide along it to touch the page.
    struct PenMount { street::V centre,axis; } mount{};
    struct Fitting {
        unsigned long long frame=kNever;
        street::V point{},axis{},clip{};
    } nib;
    struct ToolFit {
        unsigned long long frame=kNever;
        street::V centre{}, x{}, y{}, z{};
        int kind=0;
    } toolsHeld[2];
    contactpose::Atlas handAtlas;
    GLuint handTexture=0;
    void loadHands(uint32_t modelSum) {
        wchar_t path[MAX_PATH]; FILE* input=nullptr;
        if(swprintf_s(path,L"%ls\\DATA\\GYM.HGP",module_dir())<0 || _wfopen_s(&input,path,L"rb") || !input)return;
        std::vector<float> pixels;
        bool ok=handAtlas.load(input,modelSum,pixels);
        fclose(input);
        if(ok)with_texture(7,GL_TEXTURE_2D,handTexture,[&](){
            g.TexImage2D(GL_TEXTURE_2D,0,0x8814,contactpose::width,GLsizei(handAtlas.list.size()*contactpose::keys),0,GL_RGBA,GL_FLOAT,pixels.data());
            g.TexParameteri(GL_TEXTURE_2D,0x813D,0);
        });
        if(cfg_testing())log("hand: atlas valid=%d rows=%d",int(ok),int(handAtlas.list.size()));
    }
    void bind_tool(const float* joints,const float* viewRow,int kind,int side=1,const contactpose::Record* fit=nullptr){
        using street::V;
        const auto m=joints+(side?10:13)*12;
        const street::Mat wrist{{m[0],m[4],m[8]},{m[1],m[5],m[9]},{m[2],m[6],m[10]}};
        const V origin{viewRow[3]+m[3],viewRow[7]+m[7],viewRow[11]+m[11]};
        auto vector=[](const float* a){return V{a[0],a[1],a[2]};};
        const V p=origin+wrist*(fit?vector(fit->centre):V{42,54,1});
        auto axis=[&](int i,V fallback){return street::unit(wrist*(fit?vector(fit->axes[i]):fallback));};
        toolsHeld[side]={frame_id(),p,axis(0,{1,0,0}),axis(1,{0,1,0}),axis(2,{0,0,1}),kind};
        if(cfg_testing()){
            static int prev=-1;
            if(prev!=kind){ prev=kind; log("rewind: grip %d at %.2f %.2f %.2f",kind,p.x,p.y,p.z); }
        }
    }
    void bind_pen(const float* joints,const float* viewRow){
        using street::V;
        const auto m=joints+13*12;
        const street::Mat wrist{{m[0],m[4],m[8]},{m[1],m[5],m[9]},{m[2],m[6],m[10]}};
        const V origin{viewRow[3]+m[3],viewRow[7]+m[7],viewRow[11]+m[11]};
        const V axis=street::unit(wrist*mount.axis);
        const V clip=wrist*V{1,0,0};
        nib={frame_id(),origin+wrist*mount.centre,axis,clip};
    }
    bool fit_pen(props::Part& part){
        if(nib.frame!=frame_id() || nib.axis.y>-.2f)return false;
        const float grip=(nib.point.y-part.centre.y)/nib.axis.y;
        if(!(grip>0 && grip<68) || street::norm(nib.point-part.centre)>96)return false;
        part.centre=nib.point-nib.axis*grip;
        part.z=nib.axis;
        part.x=street::unit(street::cross(nib.clip,part.z));
        part.y=street::unit(street::cross(part.z,part.x));
        if(cfg_testing()){
            static unsigned long long last=kNever;
            if(last==kNever || nib.frame-last>=12){
                log("cinema: nib %.2f %.2f %.2f grip %.2f axis %.3f %.3f %.3f",
                    part.centre.x,part.centre.y,part.centre.z,grip,part.z.x,part.z.y,part.z.z);
                last=nib.frame;
            }
        }
        return true;
    }
    void load_grips(){
        wchar_t path[MAX_PATH];
        if(swprintf_s(path,L"%ls\\DATA\\GYM.GRP",module_dir())<0)return;
        FILE* f=nullptr;
        if(_wfopen_s(&f,path,L"rb") || !f)return;
        uint32_t h[3]{};
        constexpr int vertices=1874;
        std::vector<float> rows(2*vertices*4);
        static_assert(sizeof(PenMount)==24,"GRP2 mount");
        bool ok=fread(h,4,3,f)==3 && h[0]==0x32505247 && h[1]==vertices && h[2]==2 &&
                fread(rows.data(),4,rows.size(),f)==rows.size() &&
                fread(&mount,1,sizeof(mount),f)==sizeof(mount) && fgetc(f)==EOF &&
                street::norm(mount.centre)<128.f && std::abs(street::norm(mount.axis)-1.f)<.001f;
        fclose(f);
        if(!ok || !std::all_of(rows.begin(),rows.end(),[](float v){return std::abs(v)<51.f;}))return;
        with_texture(7,GL_TEXTURE_2D,grips,[&](){
            g.TexImage2D(GL_TEXTURE_2D,0,0x8814,vertices,2,0,GL_RGBA,GL_FLOAT,rows.data());
            g.TexParameteri(GL_TEXTURE_2D,0x813D,0);
        });
        if(cfg_testing())log("Home: fitted hand shapes ready");
    }
    GLint drawMesh=-1;
    struct Range { GLint first=0; GLsizei count=0; } models[props::availableModels];
    // Original local Blender mesh library. Upload once, keep item-space
    // motion separate, and never change the host VAO's attribute bindings.
    void load_set(){
        if(!g.GenBuffers || !g.BindBuffer || !g.BufferData || !g.VertexAttribPointer ||
           !g.EnableVertexAttribArray || drawMesh<0)return;
        wchar_t path[MAX_PATH];
        if(swprintf_s(path,L"%ls\\DATA\\GYM.SET",module_dir())<0)return;
        FILE* f=nullptr;
        if(_wfopen_s(&f,path,L"rb") || !f)return;
        uint32_t header[2]={};
        bool ok=fread(header,4,2,f)==2 && header[0]==0x31544553 && (header[1]==props::Saloon || header[1]==props::modelCount);
        std::vector<float> data;
        for(uint32_t j=0;ok && j<header[1];++j){
            auto& r=models[j];
            uint32_t n=0;
            if(!ok || fread(&n,4,1,f)!=1 || n<3 || n%3 || n>450000 || n+data.size()/10>1500000){ok=false;break;}
            r.first=GLint(data.size()/10);r.count=GLsizei(n);
            size_t offset=data.size();
            data.resize(offset+n*10);
            ok=fread(data.data()+offset,40,n,f)==n;
        }
        ok=ok && fgetc(f)==EOF;
        fclose(f);
        if(!ok || !std::all_of(data.begin(),data.end(),[](float v){return std::abs(v)<32768.f;})){
            log("Home: bad GYM.SET");return;
        }
        // Classic rooms do not contain the HD hall table. Reuse its exact
        // triangles, including the drawer and turned legs, in the prop VAO.
        // The local joinery axes (a,y,d) are world (z,y,x).
        auto& table = models[props::HallTable];
        table.first = GLint(data.size()/10);
        for (const auto& piece : doors::pieces()) if (piece.door == doors::kTable) {
            data.reserve(data.size()+piece.tri.size()*30);
            for (const auto& tri : piece.tri) for (const auto& v : tri.q) {
                const bool brass = tri.pic == doors::kGilt;
                const auto rgb = brass ? doors::P3{.74f,.54f,.26f} : doors::P3{.34f,.115f,.044f};
                data.insert(data.end(), {v.p.z-doors::kTableX,v.p.y-doors::kTableTop,v.p.x-doors::kTableZ0,
                            v.n.z,v.n.y,v.n.x,rgb.x*v.tint.x,rgb.y*v.tint.y,rgb.z*v.tint.z,brass?.26f:.68f});
            }
        }
        table.count = GLsizei(data.size()/10)-table.first;
        uint32_t modelSum=0;
        // Independent, optional set. A damaged file must not suppress the phone or the house.
        if(swprintf_s(path,L"%ls\\DATA\\GYM.RWT",module_dir())>0 && !_wfopen_s(&f,path,L"rb") && f) {
            constexpr int tools=props::availableModels-props::HallTable-1;
            uint32_t h[1+tools]{};
            const size_t base=data.size();
            bool valid=fread(h,4,4,f)==4 && (h[0]==0x31545752 || h[0]==0x32545752);
            const int total=h[0]==0x31545752 ? 3 : tools;
            if(valid && total>3)valid=fread(h+4,4,total-3,f)==size_t(total-3);
            for(int i=1; i<=total && valid; ++i) {
                const size_t n=h[i],off=data.size();
                if(n<3 || n>48000 || n%3){valid=false;break;}
                data.resize(off+10*n);
                valid=fread(data.data()+off,40,n,f)==n;
            }
            valid=valid && fgetc(f)==EOF && std::all_of(data.begin()+base,data.end(),[](float v){return std::abs(v)<1024.f;});
            fclose(f);
            if(valid){
                if(h[0]==0x32545752)
                    modelSum=contactpose::checksum(data.data()+base,(data.size()-base)*4,contactpose::checksum(h,sizeof h));
                GLint first=GLint(base/10);
                for(int i=1;i<=total;++i) {
                    models[props::HallTable+i]={first,GLsizei(h[i])};
                    first+=GLint(h[i]);
                }
            }else data.resize(base);
            if(cfg_testing())log("rewind: tool pack %d",int(valid));
        }
        GLint oldVao=0,oldBuffer=0;
        g.GetIntegerv(0x85B5,&oldVao);
        g.GetIntegerv(0x8894,&oldBuffer);
        g.GenVertexArrays(1,&setVao);g.GenBuffers(1,&setBuffer);
        if(!setVao || !setBuffer){setVao=0;return;}
        g.BindVertexArray(setVao);
        g.BindBuffer(0x8892,setBuffer);
        g.BufferData(0x8892,ptrdiff_t(data.size()*4),data.data(),0x88E4);
        for(GLuint i=0;i<3;++i){
            g.EnableVertexAttribArray(i);
            g.VertexAttribPointer(i,i==2?4:3,GL_FLOAT,0,40,reinterpret_cast<void*>(uintptr_t(i*12)));
        }
        g.BindBuffer(0x8892,GLuint(oldBuffer));g.BindVertexArray(GLuint(oldVao));
        load_grips();
        loadHands(modelSum);
        props::saloonReady()=header[1]==props::modelCount;
        props::modelsReady()=true;
        log("Home: Blender set ready, %zu triangles",data.size()/30);
    }
    GLuint lcd=0;
    bool tried=false;
    bool init(){
        if(tried)return program!=0;
        tried=true;
        if(!g.GenVertexArrays || !g.BindVertexArray || !g.DrawArraysInstanced)return false;
        static_assert(props::capacity==60,"match uParts");
        const char* vs=R"GLSL(#version 400 core
uniform vec4 uViewMatrix[4];
uniform mat4 uProjMatrix;
uniform vec4 uParts[240];
uniform int uMesh;
layout(location=0) in vec3 vertex;
layout(location=1) in vec3 faceNormal;
layout(location=2) in vec4 finish;
out vec3 panel;
out vec3 normal,albedo,eye,wood;
void main(){
    wood=vec3(0.);
    if(uMesh<0){
        vec4 centre=uParts[2*gl_InstanceID],shape=uParts[2*gl_InstanceID+1];
        int i=int[6](0,1,2,2,1,3)[gl_VertexID];
        vec2 uv=vec2(i&1,i>>1)*2.-1.;
        vec2 dir=normalize(shape.xz+vec2(.001,0.));
        vec3 p=centre.xyz-vec3(uViewMatrix[0].w,uViewMatrix[1].w,uViewMatrix[2].w);
        p.xz+=dir*(centre.w+length(shape.xz))*uv.x+vec2(dir.y,-dir.x)*centre.w*uv.y;
        panel=vec3(uv,-2.);albedo=vec3(shape.w);eye=normal=vec3(0.);
        gl_Position=uProjMatrix*vec4(dot(uViewMatrix[0].xyz,p),dot(uViewMatrix[1].xyz,p),dot(uViewMatrix[2].xyz,p),1.);
        return;
    }
    int id=4*gl_InstanceID;
    vec4 a=uParts[id], b=uParts[id+1], c=uParts[id+2], d=uParts[id+3];
    if(uMesh>0){
        vec3 p=a.xyz+b.xyz*vertex.x+c.xyz*vertex.y+d.xyz*vertex.z;
        vec3 nx=b.xyz,ny=c.xyz,nz=d.xyz;
        if(uMesh==13) {
            float u=clamp(vertex.z/115.2,0.,1.)*18.;
            int k=min(17,int(u));
            float t=u-float(k);
            vec3 s=uParts[4+2*k].xyz,e=uParts[6+2*k].xyz;
            nz=normalize(e-s+vec3(.00001,0.,0.));
            nx=mix(uParts[5+2*k].xyz,uParts[7+2*k].xyz,t);
            ny=normalize(cross(nz,nx)+vec3(0.,.00001,0.));
            nx=cross(ny,nz);
            p=mix(s,e,t)+nx*vertex.x+ny*vertex.y;
        } else if(uMesh==3) {
            float t=clamp(vertex.z/115.2,0.,1.);
            p.y+=a.w*4.*t*(1.-t);
            p.x-=42.*t*(1.-t);
        }
        p-=vec3(uViewMatrix[0].w,uViewMatrix[1].w,uViewMatrix[2].w);
        normal=normalize(nx*faceNormal.x+ny*faceNormal.y+nz*faceNormal.z);
        eye=-p;
        albedo=finish.rgb;
        wood=vertex/1024.;
        panel=vec3(finish.w,float(uMesh),-1.);
        gl_Position=uProjMatrix*vec4(dot(uViewMatrix[0].xyz,p),dot(uViewMatrix[1].xyz,p),dot(uViewMatrix[2].xyz,p),1.);
        return;
    }
    int triangle=gl_VertexID/6;
    int face=triangle/16, cell=triangle%16;
    int corner=int[6](0,1,2,2,1,3)[gl_VertexID%6];
    if(a.w>=4.){
        // Screen-facing badge. Its tip stays on the contact point, and its
        // depth is tested against the scene, including the Home furniture.
        vec2 uv=vec2(corner&1,corner>>1)*2.-1.;
        vec3 p=a.xyz-vec3(uViewMatrix[0].w,uViewMatrix[1].w,uViewMatrix[2].w);
        vec4 clip=uProjMatrix*vec4(dot(uViewMatrix[0].xyz,p),dot(uViewMatrix[1].xyz,p),dot(uViewMatrix[2].xyz,p),1.);
        vec2 delta=vec2(uv.x*abs(uProjMatrix[0][0]/uProjMatrix[1][1]),uv.y+1.);
        clip.xy+=delta*clip.w*b.x;
        panel=vec3(uv,a.w);
        gl_Position=clip;
        return;
    }
    vec2 uv=(vec2(cell%4,cell/4)+vec2(corner&1,corner>>1))*.5-1.;
    int axis=face/2;
    vec3 n=vec3(0.); n[axis]=((face&1)==0)?-1.:1.;
    vec3 q=n; q[(axis+1)%3]=uv.x; q[(axis+2)%3]=uv.y;
    panel=vec3(q.xy*.5+.5,a.w>1.5 && face==4?a.w-1.:0.);
    if(a.w<-.5){
        if(a.w< -1.5){
            q=normalize(q); n=q;
            q.y*=1.-.13*pow(abs(q.y),8.);
        }else{
            // Map all six faces onto a shared 16-sided drum.
            vec2 v=q.xz;
            q.xz=v*sqrt(1.-.5*v.yx*v.yx);
            if(axis!=1)n=normalize(vec3(q.x,0.,q.z));
        }
        wood=q;
        panel.z=0.;
    }else if(a.w>.5 && a.w<1.5){q=normalize(q); n=q;}
    else if(a.w<.5){
        // Reuse the existing grid. Shared edge vertices round by the same
        // world distance on every face, even on a thin asymmetric part.
        vec3 size=max(vec3(.1),vec3(length(b.xyz),length(c.xyz),length(d.xyz)));
        float r=min(14.,.23*min(size.x,min(size.y,size.z)));
        vec3 edge=step(vec3(.99),abs(q))*sign(q);
        vec3 inner=(size-r)*clamp(2.*q,-1.,1.);
        vec3 outward=normalize(edge);
        q=(inner+r*outward)/size;
        n=outward*size;
    }
    vec3 cam=vec3(uViewMatrix[0].w,uViewMatrix[1].w,uViewMatrix[2].w);
    vec3 p=a.xyz-cam+b.xyz*q.x+c.xyz*q.y+d.xyz*q.z;
    normal=normalize(b.xyz*(n.x/max(dot(b.xyz,b.xyz),.01))+
                     c.xyz*(n.y/max(dot(c.xyz,c.xyz),.01))+
                     d.xyz*(n.z/max(dot(d.xyz,d.xyz),.01)));
    albedo=vec3(b.w,c.w,d.w);
    if(a.w<-.5)panel.x=a.w;
    eye=-p;
    gl_Position=uProjMatrix*vec4(dot(uViewMatrix[0].xyz,p),dot(uViewMatrix[1].xyz,p),dot(uViewMatrix[2].xyz,p),1.);
}
)GLSL";
        const char* fs=R"GLSL(#version 400 core
in vec3 normal,albedo,eye,wood;
in vec3 panel;
uniform sampler2D uFeed;
uniform int uSignal;
out vec4 frag;
float segment(vec2 p,vec2 a,vec2 b,float r){
    vec2 ab=b-a;
    float h=clamp(dot(p-a,ab)/dot(ab,ab),0.,1.);
    return 1.-smoothstep(r-.016,r+.016,length(p-a-h*ab));
}
float figure(vec2 p,int glyph){
    float s=0.;
    vec2 a=vec2(-.22,-.40),b=vec2(.22,-.40),c=vec2(.22,.40),d=vec2(-.22,.40);
    if(glyph==1){
        s=max(segment(p,vec2(-.15,-.23),vec2(.03,-.4),.065),segment(p,vec2(.03,-.4),vec2(.03,.4),.064));
        return max(s,segment(p,vec2(-.17,.4),vec2(.21,.4),.062));
    }
    if(glyph==2)return 1.-smoothstep(.085,.11,length(p-vec2(0,.38)));
    if(glyph==3){
        s=max(segment(p,vec2(0,-.55),vec2(0,.55),.034),segment(p,a,b,.052));
        s=max(s,segment(p,d,c,.052));
        s=max(s,segment(p,a,vec2(-.22,0.),.052));
        s=max(s,segment(p,c,vec2(.22,0.),.052));
        return max(s,segment(p,vec2(-.22,0.),vec2(.22,0.),.052));
    }
    return 1.-smoothstep(.10,.16,abs(length(p*vec2(4.5,2.5))-1.));
}
// Local coordinates keep the grain, etched glass and carpet fixed to the set.
float fleck(vec2 p){
    vec3 q=fract(p.xyx*vec3(.1031,.1099,.1137));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float mottling(vec2 p){
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(fleck(i),fleck(i+vec2(1,0)),f.x),
               mix(fleck(i+vec2(0,1)),fleck(i+vec2(1,1)),f.x),f.y);
}
vec3 saloon(vec3 colour,vec3 n,int kind){
    vec2 uv=abs(n.y)>.7?wood.xy:vec2(abs(n.x)>.7?wood.y:wood.x,wood.z);
    float blur=length(fwidth(uv));
    float worn=mottling(uv*6.)-.5;
    float tooth=(mottling(uv*235.)-.5)*(1.-smoothstep(.003,.013,blur));
    if(kind==2 || kind==7){
        if(kind==7){
            float plank=floor(uv.x*5.);
            uv=uv.yx;
            float joint=abs(fract(uv.y*5.)-.5);
            colour*=.88+.21*fleck(vec2(plank,floor(uv.x*.65+plank*.31)));
            colour*=1.-.44*smoothstep(.474,.5,joint);
        }
        float grain=uv.y*71.+2.*sin(uv.x*4.+uv.y)+worn*3.4;
        float pores=mottling(vec2(uv.x*11.,grain*2.));
        float grainDetail=1.-smoothstep(.004,.019,blur);
        return colour*(.94+.39*worn+grainDetail*(.39*(pores-.5)+.09*tooth+.055*sin(grain*2.4)));
    }
    if(kind==3){
        // Eight-petal woven medallions on a diagonal wine and bottle-green ground.
        vec2 cell=vec2(uv.x+uv.y,uv.y-uv.x)*2.6;
        vec2 q=fract(cell)-.5;
        float r=length(q), angle=atan(q.y,q.x);
        float band=abs(r-.252-.06*cos(8.*angle));
        float thread=1.-smoothstep(.013,.029+blur,band);
        float edge=abs(abs(q.x)+abs(q.y)-.48);
        vec3 field=mix(colour,vec3(.066,.084,.051),.60*step(.5,mod(floor(cell.x)+floor(cell.y),2.)));
        vec3 rug=mix(field,vec3(.37,.208,.095),.66*thread+.58*(1.-smoothstep(.004,.018+blur,edge)));
        return mix(rug,colour,clamp(blur*8.,0.,.74))*(.92+.33*worn+.21*tooth);
    }
    if(kind==4){
        vec2 q=abs(fract(vec2(uv.x*5.+uv.y*3.,uv.x*5.-uv.y*3.))-.5);
        float lead=smoothstep(.454,.486,max(q.x,q.y));
        return mix(colour*(1.+.18*worn+.23*tooth+.16*cos(6.28*q.x)),vec3(.044,.039,.027),lead);
    }
    return colour*(1.+.16*worn+.17*tooth);
}
// Soft pools of contact shade for fixed furniture, in floor-plan coordinates.
float foot(vec2 centre,vec2 radius,float feather){
    return 1.-smoothstep(0.,feather,length(max(abs(wood.xy-centre)-radius,vec2(0.))));
}
float ground(){
    float shade=.81*foot(vec2(-4.72,3.17),vec2(.57,.29),.28);
    shade+=.74*foot(vec2(-4.7,5.25),vec2(.69,.21),.22);
    shade+=.60*foot(vec2(-4.6,4.34),vec2(.24,.13),.37);
    shade+=.83*foot(vec2(1.5,-3.),vec2(1.33,.84),.37);
    shade+=.72*foot(vec2(1.5,2.5),vec2(3.46,.45),.49);
    shade+=.53*foot(vec2(-7.5,-1.5),vec2(.23),.46);
    shade+=.53*foot(vec2(-7.5,3.5),vec2(.23),.46);
    shade+=.64*foot(vec2(-7.59,-4.6),vec2(.46,.18),.42);
    shade+=.64*foot(vec2(-1.06,-4.75),vec2(.46,.18),.42);
    shade+=.74*foot(vec2(-.82,-.64),vec2(.26),.45);
    shade+=.74*foot(vec2(-7.65,1.04),vec2(.26),.45);
    for(int i=0;i<5;++i){
        float axis=float[5](-1.49,-.66,2.34,3.34,4.31)[i];
        shade+=.7*foot(vec2(axis,1.49),vec2(.094),.26);
    }
    vec2 edge=min(wood.xy+vec2(10.,6.),vec2(5.,6.)-wood.xy);
    return (1.-min(shade,.83))*(.39+.61*smoothstep(0.,.91,min(edge.x,edge.y)));
}
vec3 cheque(vec2 uv){
    vec2 p=uv*vec2(2.2,1.);
    vec3 stock=vec3(.86,.91,.78)+.032*sin(250.*p.y+7.*sin(30.*p.x));
    float edge=min(min(p.x,2.2-p.x),min(p.y,1.-p.y));
    vec3 ink=vec3(.025,.105,.12);
    if(edge<.024 || (edge>.037 && edge<.045))return ink;
    if(p.y>.19 && p.y<.75 && p.x>.14 && p.x<2.06){
        vec2 q=vec2((p.x-.14)/.32,(p.y-.47)/.435);
        int i=int(q.x);
        return mix(stock,ink,figure(vec2(fract(q.x)-.5,q.y),int[6](3,1,0,2,0,0)[i]));
    }
    if(abs(p.y-.77)<.009 || abs(p.y-.18)<.007)return ink;
    if(p.y>.09 && p.y<.14 && p.x<.73 && p.x>.12 && fract(p.x*48.)>.26)return ink;
    if(p.y>.84 && p.y<.89 && p.x>.13 && p.x<1.19 && fract(p.x*25.)<.72)return ink;
    if(p.x>1.47 && p.x<2.06 && abs(p.y-.862+.037*sin(51.*p.x)+.021*cos(113.*p.x))<.013)return ink;
    return stock;
}
void main(){
    if(panel.z< -1.5){
        frag=vec4(0.,0.,0.,albedo.r*(1.-smoothstep(.18,1.,dot(panel.xy,panel.xy))));
        return;
    }
    if(panel.z>3.5){
        vec2 p=abs(panel.xy);
        float d=max(p.x+p.y,max(p.x,p.y)*1.16);
        if(d>1.)discard;
        bool side=panel.z>4.5;
        vec3 ink=vec3(.008,.013,.018);
        vec3 face=side?vec3(.06,.96,.82):vec3(1.,.61,.068);
        vec3 colour=mix(face,ink,smoothstep(.77,.91,d));
        float glyph=side?p.x+p.y-.34:min(max(p.x-.105,abs(panel.y-.118)-.242),
                                               length(panel.xy+vec2(0.,.295))-.115);
        frag=vec4(mix(colour,ink,1.-smoothstep(-.035,.035,glyph)),1.);
        return;
    }
    if(panel.z>1.5){frag=vec4(cheque(panel.xy),1.);return;}
    if(panel.z>.5 && uSignal!=0){
        vec3 picture=texture(uFeed,panel.xy).rgb;
        float raster=.94+.055*sin(panel.y*414.);
        frag=vec4(picture*vec3(.93,1.,.99)*raster+vec3(.01,.045,.05),1.);
        return;
    }
    vec3 n=normalize(normal);
    vec3 sun=normalize(vec3(.49,-.86,.3));
    if(panel.z<0.){
        vec3 view=normalize(eye);
        bool pub=panel.y>13.5 && panel.y<14.5;
        int kind=pub?int(panel.x+.001):0;
        float rough=pub?fract(panel.x):panel.x;
        vec3 paint=pub?saloon(albedo,n,kind):albedo;
        if(kind==6){frag=vec4(paint,1.);return;}
        float wrap=clamp(.18+.82*dot(n,sun),0.,1.);
        float gloss=pow(max(0.,dot(n,normalize(sun+view))),mix(124.,12.,rough));
        float rim=pow(clamp(1.-dot(n,view),0.,1.),4.);
        float strip=smoothstep(.925,.994,abs(dot(reflect(-view,n),normalize(vec3(.31,-.9,.4)))));
        vec3 key=vec3(1.,.87,.73);
        vec3 fill=vec3(.29,.30,.33)+max(-n.y,0.)*vec3(.19,.184,.16);
        vec3 lit=paint*(fill+key*.70*wrap)+(.91-rough)*(.52*gloss*key+.114*rim+.24*strip);
        if(pub){
            float glow=0.;
            const vec3 bulbs[6]=vec3[6](vec3(-4.7,4.34,1.36),vec3(-7.5,-1.5,1.39),
                vec3(-7.52,3.53,1.44),vec3(.02,2.29,1.46),vec3(2.91,2.29,1.46),vec3(1.5,-3.,1.42));
            for(int i=0;i<6;++i){
                vec3 delta=bulbs[i]-wood;
                glow+=.78/(.67+dot(delta,delta)*1.6);
            }
            lit*=vec3(.51,.49,.48)+glow*vec3(.95,.81,.54);
            if(wood.z<.023 && n.y<-.85){
                // Reflections on bare boards, diffuse wool on the walking lanes.
                lit=paint*ground()*(vec3(.31,.30,.31)+glow*vec3(.87,.72,.48));
                if(kind==7)lit+=gloss*vec3(.071,.044,.018);
            }
            if(kind==4)lit+=paint*.24;
        }
        frag=vec4(lit,1.);
        return;
    }
    float shine=pow(max(0.,dot(n,normalize(sun+normalize(eye)))),25.);
    vec3 lit=albedo*(.47+.48*max(0.,dot(n,sun))-.14*n.y)+.21*shine;
    if(panel.x< -1.5){
        lit*=.86+.22*mottling(wood.xy*16.+wood.z);
        if(wood.y<-.85 && dot(wood.xz,wood.xz)<.035)lit*=.2;
    }else if(panel.x<-.5){
        float ridge=cos(24.*atan(wood.z,wood.x+.000001));
        lit*=.81+.16*mottling(wood.xy*30.)+.12*ridge*smoothstep(.7,.99,length(wood.xz));
    }
    frag=vec4(lit,1.);
}
)GLSL";
        GLuint v=compile(GL_VERTEX_SHADER,vs,"Home props vertex",0);
        GLuint f=v?compile(GL_FRAGMENT_SHADER,fs,"Home props fragment",0):0;
        if(!f){if(v)g.DeleteShader(v);return false;}
        GLuint q=g.CreateProgram();
        g.AttachShader(q,v);g.AttachShader(q,f);g.LinkProgram(q);
        GLint ok=0;
        g.GetProgramiv(q,GL_LINK_STATUS,&ok);
        g.DetachShader(q,v);g.DeleteShader(v);
        g.DetachShader(q,f);g.DeleteShader(f);
        view=g.GetUniformLocation(q,"uViewMatrix");
        proj=g.GetUniformLocation(q,"uProjMatrix");
        parts=g.GetUniformLocation(q,"uParts");
        feed=g.GetUniformLocation(q,"uFeed");
        signal=g.GetUniformLocation(q,"uSignal");
        if(!ok || view<0 || proj<0 || parts<0 || feed<0 || signal<0){g.DeleteProgram(q);return false;}
        g.GenVertexArrays(1,&vao);
        if(!vao){g.DeleteProgram(q);return false;}
        program=q;
        drawMesh=g.GetUniformLocation(q,"uMesh");
        load_set();
        if(cfg_testing())log("Home: market and telephone renderer ready");
        return true;
    }
    void draw(){
        const auto frame=frame_id();
        if(done==frame || g_cam_frame!=frame || g_level.number!=0 || !g_level.ok)return;
        done=frame;
        inn_link::prepare();
        auto scene=props::channel().read();
        for(const auto& tool:toolsHeld)if(tool.frame==frame && tool.kind>0 && tool.kind<props::availableModels-props::HallTable && !menu_is_open() && !map_is_open())
            scene.place(props::Model(props::HallTable+tool.kind),tool.centre,tool.x,tool.y,tool.z);
        props::Part badges[objectives::capacity]{};
        static_assert(objectives::capacity<=props::capacity,"badges use the parts buffer");
        int n=0;
        if(game_in_level() && !filmplay::live() && !capture_mode() && !map_is_open() && !menu_is_open() && !wheel_is_open()){
            const auto page=objectives::channel().read();
            for(int i=0;i<page.count;++i){
                const auto& pin=page.pins[i];
                if(!pin.visible)continue;
                auto& b=badges[n++];
                b.centre={float(pin.x),float(pin.y),float(pin.z)};
                const bool side=objectives::side(pin.goal);
                b.round=side?5.f:4.f;
                b.x.x=(side?.82f:1.f)*std::fmax(.040f,23.f/std::fmax(320.f,float(g_vp_h)));
            }
        }
        if((!scene.count && !scene.meshes && !n) || !init())return;
        props::channel().available=true;
        GLint lastVao=0,lastProgram=0;
        g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_,&lastVao);
        g.GetIntegerv(0x8B8D,&lastProgram);
        const GLboolean depth=g.IsEnabled(0x0B71);
        const auto& state=st();
        const bool blend=state.blend,cull=state.cull,write=state.depth_write;
        if(!depth)g.Enable(0x0B71);
        if(blend)st_enable(GL_BLEND,false);
        if(cull)st_enable(GL_CULL_FACE,false);
        st_depth_mask(true);
        g.BindVertexArray(vao);g.UseProgram(program);
        g.ProgramUniform4fv(program,view,4,g_fx.view);
        g.ProgramUniformMatrix4fv(program,proj,1,0,g_cam_proj);
        const GLint unit=7;
        const GLint show=scene.broadcast>=0 && scene.broadcast<inn_link::frames &&
                         inn_link::ready.load(std::memory_order_acquire);
        GLint active=0,bound=0;
        if(show){
            g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
            g.ActiveTexture(GL_TEXTURE0+unit);
            g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
            if(uploaded!=scene.broadcast){
                with_texture(unit,GL_TEXTURE_2D,lcd,[&](){
                    const auto* data=inn_link::pixels.data()+inn_link::stride*scene.broadcast;
                    if(uploaded<0) {
                        g.TexParameteri(GL_TEXTURE_2D,0x813D /* GL_TEXTURE_MAX_LEVEL */,0);
                        g.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,inn_link::width,inn_link::height,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
                    }
                    else g.TexSubImage2D(GL_TEXTURE_2D,0,0,0,inn_link::width,inn_link::height,GL_RGBA,GL_UNSIGNED_BYTE,data);
                });
                if(cfg_testing() && scene.broadcast%12==0)log("Home: display frame %d",scene.broadcast);
                uploaded=scene.broadcast;
            }else g.BindTexture(GL_TEXTURE_2D,lcd);
        }
        g.ProgramUniform1iv(program,feed,1,&unit);
        g.ProgramUniform1iv(program,signal,1,&show);
        auto drawParts=[&](const props::Scene& batch){
            if(!batch.count)return;
            g.ProgramUniform4fv(program,parts,4*batch.count,reinterpret_cast<const float*>(batch.parts));
            g.DrawArraysInstanced(GL_TRIANGLES,0,6*16*6,batch.count);
        };
        drawParts(scene);
        if(scene.shadowCount && drawMesh>=0){
            static_assert(sizeof(props::Scene::Shade)==8*sizeof(float),"contact shadow layout");
            const GLenum src=state.src,dst=state.dst;
            const GLint shadow=-1,off=0;
            st_depth_mask(false);
            st_enable(GL_BLEND,true);
            st_blend_func(1,0x0303); // premultiplied alpha
            g.ProgramUniform1iv(program,drawMesh,1,&shadow);
            g.ProgramUniform4fv(program,parts,scene.shadowCount*2,reinterpret_cast<const float*>(scene.shadows));
            g.DrawArraysInstanced(GL_TRIANGLES,0,6,scene.shadowCount);
            g.ProgramUniform1iv(program,drawMesh,1,&off);
            st_blend_func(src,dst);
            st_enable(GL_BLEND,false);
        }
        if(n){
            // With its depth: the sky and the air come later and would cover whatever stands before them.
            st_depth_mask(true);
            g.ProgramUniform4fv(program,parts,4*n,reinterpret_cast<const float*>(badges));
            g.DrawArraysInstanced(GL_TRIANGLES,0,6,n);
        }
        if(setVao && scene.meshes){
            st_depth_mask(true);
            g.BindVertexArray(setVao);
            for(int j=0;j<scene.meshes;++j){
                auto& instance=scene.mesh[j];
                if(instance.id==props::Pen && scene.penGrip>0 && !fit_pen(instance.transform))continue;
                const GLint index=instance.id+1;
                const auto& range=models[instance.id];
                g.ProgramUniform1iv(program,drawMesh,1,&index);
                g.ProgramUniform4fv(program,parts,4,reinterpret_cast<const float*>(&instance.transform));
                if(instance.id==props::Braid){
                    static_assert(propfx::Cable::links==18 && sizeof(props::Scene::Knot)==8*sizeof(float),"braid layout");
                    g.ProgramUniform4fv(program,parts+4,38,reinterpret_cast<const float*>(scene.cord));
                }
                g.DrawArraysInstanced(GL_TRIANGLES,range.first,range.count,1);
            }
            const GLint off=0;
            g.ProgramUniform1iv(program,drawMesh,1,&off);
        }
        if(show){g.BindTexture(GL_TEXTURE_2D,GLuint(bound));g.ActiveTexture(GLenum(active));}
        g.BindVertexArray(GLuint(lastVao));g.UseProgram(GLuint(lastProgram));
        st_depth_mask(write);
        if(cull)st_enable(GL_CULL_FACE,true);
        if(blend)st_enable(GL_BLEND,true);
        if(!depth)g.Disable(0x0B71);
    }
};
PropPass g_props;
