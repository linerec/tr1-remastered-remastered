// Beside the guard's case. All file and GL work stays on the render thread.
namespace print1908 {
constexpr kit::V3 centre{43.98f*1024,-1945,46.42f*1024};
constexpr int width=1120,height=916,levels=11;
int bytes(int w,int h){return ((w+3)/4)*((h+3)/4)*8;}

struct Binding {
    GLint active=0,bound=0;
    Binding(){
        g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
        g.ActiveTexture(GL_TEXTURE0+7);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
    }
    ~Binding(){g.BindTexture(GL_TEXTURE_2D,GLuint(bound));g.ActiveTexture(GLenum(active));}
};

struct Print {
    GLuint texture=0,program=0,vao=0;
    GLint view=-1,projection=-1;
    int count=0;
    bool home=false,ready=false,tried=false;

    void enter(bool here,const wchar_t* dir){
        if(home==here)return;
        home=here;
        ready=false;
        if(!home)return;
        FILE* f=nullptr;
        if(_wfopen_s(&f,(std::wstring(dir)+L"\\trr_city\\print1908.dds").c_str(),L"rb"))return;
        uint32_t header[32]={};
        size_t size=0;
        for(int i=0;i<levels;++i)size+=bytes((std::max)(1,width>>i),(std::max)(1,height>>i));
        std::vector<unsigned char> data(size);
        bool ok=fread(header,1,sizeof header,f)==sizeof header && header[0]==0x20534444 && header[1]==124 &&
            header[3]==height && header[4]==width && header[7]==levels && header[19]==32 &&
            header[21]==0x31545844 && fread(data.data(),1,size,f)==size && fgetc(f)==EOF;
        fclose(f);
        if(!ok)return;
        using Upload=void(RK_API*)(GLenum,GLint,GLenum,GLsizei,GLsizei,GLint,GLsizei,const void*);
        static Upload upload=nullptr;
        if(!upload && !load(upload,"glCompressedTexImage2D"))return;
        Binding saved;
        if(!texture)g.GenTextures(1,&texture);
        if(!texture)return;
        g.BindTexture(GL_TEXTURE_2D,texture);
        g.TexParameteri(GL_TEXTURE_2D,0x2801,0x2703);
        g.TexParameteri(GL_TEXTURE_2D,0x2800,0x2601);
        g.TexParameteri(GL_TEXTURE_2D,0x2802,0x812f);
        g.TexParameteri(GL_TEXTURE_2D,0x2803,0x812f);
        GLint unpack=0;
        g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack);
        if(unpack)g.BindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        auto p=data.data();
        for(int i=0;i<levels;++i){
            int w=(std::max)(1,width>>i),h=(std::max)(1,height>>i),n=bytes(w,h);
            upload(GL_TEXTURE_2D,i,0x83f0,w,h,0,n,p);
            p+=n;
        }
        if(unpack)g.BindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(unpack));
        ready=true;
    }

    // Mitres follow the moulding round the four corners. Depth zero is the back.
    kit::Mesh frame(kit::Mat at){
        using namespace kit;
        Mesh m;
        const Paint oak{0x413730,.41f},gilt{0xc29858,.37f,.8f},black{0x141214,.63f};
        auto rail=[&](float a,float z,float b,float w,Paint paint){
            for(int i=0;i<4;++i){
                float x=i%2?206.f:248.f,y=454-x;
                float u=i*500.f;
                m.put(at*rz(i*90*kDeg)).with(paint).quad({-x+a,-y+a,z},{x-a,-y+a,z},
                                                        {x-b,-y+b,w},{-x+b,-y+b,w},u,b+.2f*w,u+2*x,a+.2f*z);
            }
        };
        rail(0,0,0,15,oak);
        rail(0,15,2,18,oak);
        rail(2,18,3,19,oak);
        rail(3,19,4,19,oak);
        rail(4,19,5,18,oak);
        rail(5,18,7,15,black);
        rail(7,15,9,16,oak);
        rail(9,16,13,11,oak);
        rail(13,11,14,11,black);
        rail(14,11,15,13,gilt);
        rail(15,13,17,13,gilt);
        rail(17,13,19,10,gilt);
        rail(19,10,19,7,black);
        // The photograph occupies 1024 x 819 texels in the mount.
        constexpr float x=210.f*width/1024,y=168.f*height/819;
        m.put(at).with({0xffffff,.86f,0,PRINT}).sheet(-x,-y,x,y,7);
        return m;
    }

    bool init(kit::Mat at){
        if(tried)return program!=0;
        tried=true;
        const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 colour;
layout(location=4) in vec3 material;
uniform vec4 rows[3];
uniform mat4 projection;
out vec3 eye,N,C,K;
out vec2 st;
void main(){
    eye=vec3(rows[0].w,rows[1].w,rows[2].w)-point;
    gl_Position=projection*vec4(-dot(rows[0].xyz,eye),-dot(rows[1].xyz,eye),-dot(rows[2].xyz,eye),1.);
    N=norm;st=uv;C=colour;K=material;
}
)GLSL";
        const char* fs=R"GLSL(#version 330 core
uniform sampler2D plate;
in vec3 eye,N,C,K;
in vec2 st;
out vec4 frag;
float salt(vec2 p){
    vec3 q=fract(p.xyx*.1031);
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float grain(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f*=f*(3.-2.*f);
    return mix(mix(salt(i),salt(i+vec2(1,0)),f.x),mix(salt(i+vec2(0,1)),salt(i+1.),f.x),f.y);
}
void main(){
    vec3 n=normalize(N),v=normalize(eye);
    if(dot(n,v)<0.)n=-n;
    vec3 r=reflect(-v,n);
    // The case's key and fill, with a high window caught in the glass.
    vec3 sun=normalize(vec3(-.49,-.71,.45)),cool=normalize(vec3(.83,-.2,-.32));
    float light=.32+.67*max(0.,dot(n,sun))+.35*max(0.,dot(n,cool))-.12*n.y;
    float rim=pow(1.-min(1.,abs(dot(n,v))),3.);
    if(K.z>.03){
        vec3 texel=texture(plate,st).rgb;
        float silver=dot(texel,vec3(.25,.5,.25));
        vec2 d=abs(st*vec2(1120,916)-vec2(560,457.5));
        vec3 tone=(d.x<512. && d.y<409.5)?vec3(1.12,1.108,1.085):vec3(1.03,.99,.92);
        float panes=smoothstep(.04,.55,cos(34.*r.z+4.*r.y));
        float window=panes*smoothstep(-.08,.12,-r.y)*(1.-smoothstep(.24,.4,abs(r.z+.1)));
        vec3 glass=vec3(.39,.52,.56);
        frag=vec4(pow(mix(tone*silver*light,glass,.023+.16*rim+.063*window),vec3(2.2)),1.);
        return;
    }
    vec2 cut=st+vec2(0.,.34*sin(st.x*.061)+.11*sin(st.x*.26));
    float pore=grain(cut*vec2(.13,2.1))+.23*sin(cut.y*4.);
    float wear=.65*grain(cut*vec2(.48,1.2))+.35*grain(st*vec2(.075,.76));
    vec3 wood=C*(.68+.61*pore);
    vec3 base=K.y>.5?mix(C,vec3(.41,.25,.15),smoothstep(.58,.86,wear)):wood;
    float bar=pow(max(0.,dot(r,sun)),16.)+.52*pow(max(0.,dot(r,cool)),11.);
    float glint=pow(max(0.,dot(n,normalize(sun+v))),mix(165.,14.,K.x));
    frag=vec4(pow(base*light+vec3(1.,.87,.69)*(.48*bar+.48*glint+.39*rim)*(1.-K.x),vec3(2.2)),1.);
}
)GLSL";
        GLuint v=compile(GL_VERTEX_SHADER,vs,"Print vertex",0),f=compile(GL_FRAGMENT_SHADER,fs,"Print fragment",0);
        if(!v || !f){if(v)g.DeleteShader(v);if(f)g.DeleteShader(f);return false;}
        GLuint q=g.CreateProgram();
        g.AttachShader(q,v);g.AttachShader(q,f);g.LinkProgram(q);
        g.DeleteShader(v);g.DeleteShader(f);
        GLint ok=0;
        g.GetProgramiv(q,GL_LINK_STATUS,&ok);
        if(!ok){g.DeleteProgram(q);return false;}
        program=q;
        view=g.GetUniformLocation(q,"rows");
        projection=g.GetUniformLocation(q,"projection");
        const GLint unit=7;
        g.ProgramUniform1iv(q,g.GetUniformLocation(q,"plate"),1,&unit);
        at.t=centre;
        auto mesh=frame(at);
        std::vector<kit::Vertex> data;
        for(auto i:mesh.i)data.push_back(mesh.v[i]);
        count=int(data.size());
        GLint saved=0;
        GLuint buffer=0;
        g.GetIntegerv(0x8894,&saved);
        g.GenVertexArrays(1,&vao);g.BindVertexArray(vao);
        g.GenBuffers(1,&buffer);g.BindBuffer(0x8892,buffer);
        g.BufferData(0x8892,ptrdiff_t(data.size()*sizeof(kit::Vertex)),data.data(),0x88e4);
        auto attribute=[](GLuint k,int size,GLenum type,int norm,size_t offset){
            g.EnableVertexAttribArray(k);
            g.VertexAttribPointer(k,size,type,GLboolean(norm),sizeof(kit::Vertex),reinterpret_cast<void*>(offset));
        };
        attribute(0,3,0x1406,0,0);attribute(1,3,0x1400,1,12);attribute(2,2,0x1406,0,16);
        attribute(3,3,0x1401,1,24);attribute(4,3,0x1401,1,28);
        g.BindBuffer(0x8892,GLuint(saved));
        return true;
    }
    void draw(const LampPass& pass,const kit::Mat& at,const float* rows,const float* proj){
        kit::V3 eye{rows[3],rows[7],rows[11]};
        if(!ready || eye.x>=centre.x || kit::length(eye-centre)>6000 || !init(at))return;
        Binding saved;
        g.BindTexture(GL_TEXTURE_2D,texture);
        g.BindVertexArray(vao);g.UseProgram(program);
        g.ProgramUniform4fv(program,view,3,rows);
        g.ProgramUniformMatrix4fv(program,projection,1,0,proj);
        g.DrawArraysInstanced(GL_TRIANGLES,0,count,1);
        g.BindVertexArray(pass.vao);g.UseProgram(pass.program);
    }
} picture;
}
