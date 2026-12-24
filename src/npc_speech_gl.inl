// Apply mouth offsets in the speaker's bind space, then skin as usual.
void add_speech(std::string& vs,std::string& fs){
    const char* decl="vec4 coord = vec4(aCoord, 1.0);";
    const auto p=vs.find(decl),a=vs.find("void main("),b=fs.find("void main(");
    if(p==std::string::npos || a==std::string::npos || b==std::string::npos ||
       vs.find("uJoints[",p)==std::string::npos || vs.find("aLight",p)==std::string::npos ||
       fs.find("out vec4 fragColor;")==std::string::npos)return;
    vs.insert(p+std::strlen(decl),R"GLSL(
    rkLip=vec4(0.);
    if(uSpeech[0].w<0.){
        if(uSpeech[0].w==-5.){
            int n=int(uSpeech[0].z);
            int side=gl_VertexID<n?0:1;
            float row=uSpeech[0][side];
            if(row>=0. && gl_VertexID>=0 && gl_VertexID<n*2 &&
               ((side==0 && coord.x<0. && abs(aLight.x-13.)<1.1) ||
                (side==1 && coord.x>0. && abs(aLight.x-10.)<1.1))){
                int vertex=gl_VertexID-side*n;
                float stage=uSpeech[1][side]*3.;
                int lo=min(2,int(stage));
                int y=int(row)+lo;
                vec4 q=texelFetch(uGrip,ivec2(vertex,y),0);
                vec3 prev=lo==0?vec3(0.):texelFetch(uGrip,ivec2(vertex,y-1),0).xyz;
                coord.xyz+=mix(prev,q.xyz,stage-float(lo))*q.w;
            }
        }else if(uSpeech[0].w==-4.){
            // Book-local millimetres, measured from the inside of the held
            // board. Seat the pads, keeping the nail side rounded. The thumb
            // rolls onto the overhang so the free leaves can close past it.
            if(coord.x<0. && abs(aLight.x-13.)<1.1 && coord.y>24.){
                vec3 p=(coord.xyz+vec3(68.,-5.,4.))*vec3(1.,-1.,1.)*(1000./434.);
                vec3 up=vec3(-.724,-.531,-.441), endAxis=vec3(-.397,.842,-.365);
                float y=dot(p,up)-23., z=dot(p,endAxis)+222.;
                float index=smoothstep(-.4,4.,coord.z);
                float curl=mix(3.4,8.0,index)*(1.-smoothstep(71.,102.,z));
                float dy=-min(curl,max(0.,y-16.1))*smoothstep(9.,17.,y);
                float thumb=(1.-smoothstep(-3.,7.,y))*smoothstep(6.,10.,coord.z)*
                            (1.-smoothstep(108.,133.,z));
                dy+=thumb*min(12.,max(0.,10.-y));
                vec3 slide=dy*up+thumb*6.4*endAxis;
                // The shorter outside fingers have to reach the edge before
                // pressing down. Stop at the cover, also at the UV seams.
                vec3 surface=vec3(-.745,-.544,-.386), along=vec3(-.352,.812,-.465);
                float reach=(1.-smoothstep(-14.,-8.,coord.z))*smoothstep(42.,58.,coord.y);
                slide-=along*13.*reach;
                float depth=dot(p+slide,along)+215.32;
                float padHeight=dot(p+slide,surface)-23.98;
                float outside=1.-smoothstep(-9.,-1.,coord.z);
                float settle=(1.-smoothstep(92.,111.,depth))*smoothstep(10.,16.,padHeight);
                float pressure=1.8+1.6*outside+5.2*reach;
                slide-=surface*min(pressure,max(0.,padHeight-16.05))*settle;
                coord.xyz+=slide*vec3(1.,-1.,1.)*(.434*uSpeech[0].x);
            }
        }else if(uSpeech[0].w==-3.){
            // Two fingers out, ring and little finger folded at both joints, the thumb up beside them. The same bind space as below.
            if(abs(aLight.x-10.)<1.1 && coord.x>0. && coord.y>22.){
                vec3 p=coord.xyz;
                float fold=uSpeech[0].x*(1.-smoothstep(-6.,-1.,p.z))*smoothstep(36.,48.,p.y);
                vec2 e=p.xy-vec2(59.,67.);
                float b=1.45*fold*smoothstep(-3.,5.,e.y), c=cos(b), s=sin(b);
                if(e.y>-3.)p.xy=vec2(59.,67.)+mat2(c,s,-s,c)*e;
                vec2 d=p.xy-vec2(59.,44.);
                b=1.40*fold; c=cos(b); s=sin(b);
                p.xy=vec2(59.,44.)+mat2(c,s,-s,c)*d;
                coord.xyz=p;
            }
        }else if(uSpeech[0].w==-2.){
            // Positive X is the right bare or gloved hand. Bind space keeps
            // duplicate seam points together and leaves the cuff untouched.
            if(abs(aLight.x-10.)<1.1 && coord.x>0. && coord.y>22.){
                vec3 p=coord.xyz;
                float thumb=smoothstep(6.,14.,p.z)*smoothstep(22.,40.,p.y)*
                            (1.-smoothstep(48.,59.,p.y))*(1.-smoothstep(53.,62.,p.x));
                p.xz-=vec2(1.,.5)*uSpeech[0].z*thumb;
                vec2 d=p.xy-vec2(59.,44.);
                float bend=mix(uSpeech[0].y,uSpeech[0].x,smoothstep(-14.,9.,p.z));
                bend*=smoothstep(35.,49.,p.y)*(.55+.45*smoothstep(5.,26.,length(d)));
                float c=cos(bend),s=sin(bend);
                coord.xyz=vec3(vec2(59.,44.)+mat2(c,s,-s,c)*d,p.z);
            }
        }else if(gl_VertexID>=0 && gl_VertexID<1874){
            int side=gl_VertexID<937?0:1;
            if((side==0 && abs(aLight.x-13.)<1.1) || (side==1 && abs(aLight.x-10.)<1.1)){
                float load=uSpeech[0][side];
                vec3 delta=texelFetch(uGrip,ivec2(gl_VertexID,side),0).xyz;
                if(side==1 && load>0.){
                    // Wrap middle and ring first, index then thumb. Use bind
                    // coordinates so vertices shared across UV seams agree.
                    vec3 p=coord.xyz;
                    float thumb=smoothstep(5.,13.,p.z)*(1.-smoothstep(49.,61.,p.x))*(1.-smoothstep(45.,58.,p.y));
                    float late=.15*smoothstep(2.,14.,p.z)+.09*smoothstep(5.,17.,-p.z)+.13*thumb;
                    float curl=smoothstep(late,.83+.55*late,load);
                    vec3 end=p+delta;
                    float pad=smoothstep(49.,72.,p.y)*(1.-thumb);
                    // Roll the tips towards the inside edge of the arch.
                    float a=pad*(.15+.06*smoothstep(-10.,9.,p.z));
                    vec2 r=end.xy-vec2(55.,45.);
                    end.xy=vec2(55.,45.)+mat2(cos(a),sin(a),-sin(a),cos(a))*r;
                    end.xz+=thumb*vec2(-.8,-1.4)*smoothstep(22.,40.,p.y);
                    coord.xyz=mix(p,end,curl);
                    coord.x-=2.1*pad*4.*curl*(1.-curl);
                }else coord.xyz+=delta*load;
            }
        }
    }
    if(uSpeech[0].w>0.){
        vec3 anchor=vec3(uJoints[0].w,uJoints[1].w,uJoints[2].w)+
                    vec3(uViewMatrix[0].w,uViewMatrix[1].w,uViewMatrix[2].w);
        vec3 dist=anchor-uSpeech[0].xyz;
        vec4 v=uSpeech[1], m=uSpeech[2];
        bool matchActor=length(dist.xz)<155. && abs(dist.y)<900.;
        // Keep the two Home performances empty-handed. The stock meshes
        // attach stage props to one hand, one as two disjoint index spans.
        // Natla's man shares his rig with a stage encounter. Only his
        // separate prop material, only in Kingsmere, is suppressed.
        if(uSpeech[0].w==3. && anchor.z>499712. &&
           gl_VertexID>=17724 && gl_VertexID<=18802 && abs(aLight.x-13.)<.25)
            rkLip.w=-1.;
        bool hood=uSpeech[3].w==1.;
        if(matchActor && ((uSpeech[3].w==2. && abs(aLight.x-9.)<.25) ||
            (hood && abs(aLight.x-13.)<.25 && ((gl_VertexID>=1744 && gl_VertexID<=1920) ||
                                               (gl_VertexID>=2357 && gl_VertexID<=2366)))))
            rkLip.w=-1.;
        if(matchActor && abs(aLight.x-v.x)<.25){
            vec3 d=coord.xyz-vec3(0.,v.y,v.z);
            float x=d.x/v.w;
            float side=1.-smoothstep(.56,1.65,abs(x));
            float face=smoothstep(-16.,-4.,d.z)*(1.-smoothstep(10.,28.,abs(d.y)));
            float bottom=smoothstep(-1.8,1.65,d.y);
            float gape=m.x*(1.-.47*m.w);
            coord.y+=face*side*(mix(-1.7,7.9,bottom)*gape-bottom*m.w);
            coord.x+=face*side*x*(2.3*m.z-2.7*m.y);
            coord.z+=face*side*(2.5*m.y-bottom*(1.9*m.w+gape));
            vec3 mood=uSpeech[3].xyz;
            float corner=abs(x)*side*face;
            // The host leads with one corner. Keep the lip seal on M/B/P.
            bool host=uSpeech[0].w==3.;
            float curl=host ? mix(.58,1.40,smoothstep(-.68,.68,x)) : 1.;
            // Spread the pull across the outer lip instead of pinching a
            // single row of vertices when the smile overlaps a wide vowel.
            if(host)corner=smoothstep(.14,1.04,abs(x))*face*(1.-smoothstep(1.,1.78,abs(x)));
            // The host's mouth is set in a permanent frown on the bind mesh.
            // Lift the commissure and bunch the cheek above it, not the nose.
            if(host){
                float cheek=smoothstep(-19.,-6.,d.z)*smoothstep(.36,1.,abs(x))*
                    (1.-smoothstep(1.2,1.96,abs(x)))*(1.-smoothstep(2.,15.,abs(d.y+9.)));
                float pull=max(0.,mood.x)*curl;
                coord.y-=pull*(1.85*cheek+.85*corner);
                coord.z+=.86*pull*cheek;
                coord.x+=.64*x*side*face*pull;
            }
            coord.y-=2.35*corner*mood.x*curl;
            coord.x+=1.2*x*side*face*mood.x*curl;
            // The brows and lids are part of the same rigid head as the lips.
            float mask=smoothstep(-29.,-9.,d.z)*(1.-smoothstep(1.6,2.3,abs(x)));
            float h=d.y/v.w;
            float arch=1.-smoothstep(.18,.83,abs(h+2.57));
            float lid=1.-smoothstep(.0,.48,abs(h+1.92));
            float raise=host ? mix(-.12,1.69,smoothstep(-.43,.43,x)) : (x<0.?.57:1.);
            coord.y+=mask*(2.3*lid*mood.z-3.35*arch*mood.y*raise);
            // Cloth moves with the jaw. Never paint a mouth over it.
            rkLip=vec4(x,d.y,face,hood ? 0. : gape);
            if(uSpeech[3].w>.5)rkLip.z+=2.;
        }
    }
)GLSL");
    vs.insert(a,"uniform sampler2D uGrip;\nuniform vec4 uSpeech[4];\nout vec4 rkLip;\n");
    fs.replace(b,std::strlen("void main("),"in vec4 rkLip;\nvoid rkDialogueBase(");
    fs+=R"GLSL(
void main(){
    rkDialogueBase();
    if(rkLip.w<-.5)discard;
    float nearFace=rkLip.z;
    if(nearFace>1.5){
        nearFace-=2.;
        fragColor.rgb=fragColor.rgb*1.34+vec3(.018,.015,.011);
    }
    if(rkLip.w>.03 && nearFace>.3){
        float span=1.-smoothstep(.52,1.,abs(rkLip.x));
        float d=rkLip.y-.7*rkLip.x*rkLip.x;
        float gap=span*(.3+1.45*rkLip.w);
        float cover=(1.-smoothstep(gap*.5,gap+.45,abs(d)))*span;
        float light=clamp(dot(fragColor.rgb,vec3(.3,.5,.2)),.04,.8);
        vec3 cavity=vec3(.19,.065,.055)*light;
        vec3 teeth=vec3(.98,.92,.83)*light;
        vec3 inside=mix(cavity,teeth,smoothstep(.26,.9,-d)*.82);
        fragColor.rgb=mix(fragColor.rgb,inside,cover*nearFace*min(1.,3.5*rkLip.w));
    }
}
)GLSL";
}
