// Add one solid mesh at load. Borrow the receiver's head binding and ear position.
Mesh mobile(const Vertex* v,size_t nv,const uint16_t* ix,size_t ni,const Mesh* meshes,size_t nm) {
    Vertex vertices[120]{};
    uint16_t indices[180]{};
    unsigned n=0,h=0;
    const Mesh* receiver=nullptr;
    for(size_t i=0;i<st.looks_n && !receiver;++i) {
        unsigned id=st.looks[i].bit[13].mesh;
        if(id && id<nm && meshes[id].count[0]) receiver=meshes+id;
    }
    if(receiver) {
        float mid[3]={};
        const auto& m=*receiver;
        for(unsigned i=0;i<m.count[0];++i) {
            const auto& a=v[m.base[0]+ix[m.first[0]+i]];
            for(int j=0;j<3;++j) mid[j]+=a.p[j]/float(m.count[0]);
        }
        auto box=[&](float x,float y,float z,float w,float height,float depth,int colour) {
            for(int k=0;k<3;++k) for(int side:{-1,1}) {
                unsigned start=n;
                for(int l=0;l<4;++l) {
                    auto& a=vertices[n++];
                    int dir[3];
                    dir[k]=side;dir[(k+1)%3]=(l==1 || l==2)?1:-1;dir[(k+2)%3]=side*(l>=2?1:-1);
                    float u=x+w*dir[0]*.5f,b=y+height*dir[1]*.5f,c=z+depth*dir[2]*.5f;
                    a.p[0]=int16_t(mid[0]+12*u);a.p[1]=int16_t(mid[1]+12*(.82f*b+.57f*c));
                    a.p[2]=int16_t(mid[2]+12*(.82f*c-.57f*b));
                    a.p[3]=int16_t(240+colour*256);
                    a.n[0]=int8_t(k==0?side*127:0);
                    a.n[1]=int8_t(side*(k==1?104:k==2?72:0));a.n[2]=int8_t(side*(k==1?-72:k==2?104:0));
                    a.bone[0]=v[m.base[0]+ix[m.first[0]]].bone[0];a.weight[0]=255;
                }
                for(int j:{0,1,2,2,3,0}) indices[h++]=uint16_t(start+j);
            }
        };
        box(-12,0,0,35,151,52,3);
        box(-21,-9,0,22,106,47,11);
        box(-23,81,8,15,15,15,3);
        box(-23,119,8,8,69,8,3);
        box(-23,154,8,10,5,10,3);
    }
    auto extend=[](const void* data,size_t size,const void* add,size_t extra) {
        GLuint b=buffer(nullptr,size+extra);
        gl.NamedBufferSubData(b,0,GLintptr(size),data);
        if(extra) gl.NamedBufferSubData(b,GLintptr(size),GLintptr(extra),add);
        return b;
    };
    st.vb=extend(v,nv*sizeof(Vertex),vertices,n*sizeof(Vertex));
    st.ib=extend(ix,ni*2,indices,h*2);
    Mesh result{};
    for(int i=0;i<4;++i) {result.first[i]=uint32_t(ni);result.base[i]=uint32_t(nv);result.count[i]=h;}
    return result;
}
