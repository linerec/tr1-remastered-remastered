void labels(paint::Canvas& c,bool ko) {
    const wchar_t* words[]={L"I    /    14 VI 89",L"II    /    LIAS",L"III    /    L. CROFT"};
    const wchar_t* korean[]={L"I    /    89. 6. 14",L"II    /    \ub9ac\uc544\uc2a4\uce35",L"III    /    L. \ud06c\ub85c\ud504\ud2b8"};
    for (int i=0;i<3;++i) {
        float y=340.f*i;
        c.box(0,y,1024,330,0xfff4e6bd);
        c.frame(24,y+22,976,286,0xff864326,8);
        c.text(ko?korean[i]:words[i],ko?L"Batang":L"Times New Roman",120,0xff2e251d,34,y+86,956,paint::Canvas::CENTRE,true,!ko);
    }
    c.speckle(16,.12f);
}
void shell(Mesh& m,Mat at,float r,int l) {
    m.put(at);
    patch(m,l?25:86,l?4:8,[&](float t,float u){
        const float a=t*13.9f, f=r*std::exp((t-1)*2.3f), w=f*.44f*(1+.115f*sin(13*a+2*a*t-u*3));
        return polar(a,f+w*cos(u*tau),w*.75f*sin(u*tau)+f*.045f);
    },[](float t,float u,V3){
        return Paint{mix(0x815737,0xedbf82,t),.77f,0,STONE,.54f+.39f*sin(u*pi)+.07f*sin(13*13.9f*t+27.8f*t*t-u*3)};
    },false);
}
// A plaster positive. Same nick in the fourth outside lug of both casts.
void sole(Mesh& m,Mat at,int l) {
    const Paint plaster{0xf5ead4,.79f,0,STONE};
    const auto size=[](float t) {
        return 16.2f+6.6f*bell((t-.70f)/.2f)-4*bell((t-.37f)/.112f);
    };
    const auto centre=[](float t){return 2.5f*sin(6*t+1)+6*ease((t-.69f)*3);};
    m.put(at);
    patch(m,detail(l,18,10,6),detail(l,31,16,8),[&](float u,float t){
        const float a=tau*u, w=size(t)*std::sqrt(sat(std::min(t,1-t)*5.9f));
        return V3{centre(t)+w*sin(a),16+4.3f*cos(a),58-116*t};
    },[&](float,float,V3 p){return shade(plaster,.36f+.41f*sat((p.y-15)/5));});
    if (l==2) return;
    m.put(at*rx(-pi*.5f));
    for (int j=0;j<12;++j) {
        if (j==4) continue;
        const float y=j*9.1f-50, t=(y+58)/116, w=size(t)*std::sqrt(sat(std::min(t,1-t)*5.9f)), x=centre(t);
        for (float s:{-1.f,1.f}) {
            const float a=x+s*1.1f, b=x+s*(w-(j==8 && s<0?8:1.7f)), h=j<4?24.6f:23.8f;
            const V3 q[]={{a,y+1,h},{b,y-3,h},{b,y+3,h},{a,y+7,h}};
            m.with(plaster).quad(q[0],q[1],q[2],q[3]);
            for (int k=0;k<4;k++) {
                V3 c=q[k],d=q[(k+1)%4];
                m.with(shade(plaster,.58f)).quad(c,d,{d.x,d.y,16},{c.x,c.y,16});
            }
            if (!l) {
                // Scallops in the heel and two cuts from a damaged hobnail.
                m.with(shade(plaster,.57f)).sheet(b-s*4,y-.44f,b,y+.45f,h+.05f);
                for (int i=0;i<2;++i) {
                    V3 d=lerp(q[i],q[(i+1)%4],.5f);
                    m.with(shade(plaster,.83f)).quad(q[i],d,d+V3{0,.5f,.12f},q[i]+V3{0,.5f,.12f});
                }
                if (j==8 && s<0) for (int i=0;i<2;++i)
                    m.with(shade(plaster,.27f)).quad({b,y-3+i*1.5f,h+.1f},{b+5,y+3,h+.1f},
                        {b+4,y+3,h+.1f},{b,y-1.9f+i*1.5f,h+.1f});
            }
        }
    }
}
void cast_make(int part,int l,Mesh& m) {
    const Paint walnut{0x935431,.4f,0,WOOD}, velvet{0x2c4f50,.95f,0,kit::CLOTH};
    for (int k=part?2:0;k<(part?3:2);k++) {
        const Mat a=move({(k-.5f)*108,3,0})*ry(k==0?-.031f:.012f);
        m.put(a);
        block(m,walnut,{-51,0,-94},{51,5,94},l?0:1.3f);
        block(m,velvet,{-49,5,-92},{49,6,92});
        for (float s:{-1.f,1.f}) {
            block(m,walnut,{s*49-2,4,-94},{s*49+2,13,94},l?0.f:1.f);
            block(m,walnut,{-47,4,s*92-2},{47,13,s*92+2},l?0.f:1.f);
        }
        m.put(a*move({0,9,78})*rx(-1.37f));
        block(m,bronze,{-28,-8,-3},{28,8,0},l?0:.6f);
        m.with(ink).sheet(-26,-7,26,7,.1f,0,k*340.f/1024,1,(k*340+330.f)/1024);
        if (!l) {
            for (float x:{-26.8f,26.8f}) bead(m,gold,{x,0,.08f},{.64f,.64f,.38f},7,3);
            m.put(a);
            for (float s:{-1.f,1.f}) for (float t:{-1.f,1.f}) {
                block(m,bronze,{s*46-5,12.6f,t*89-5},{s*46+5,13.5f,t*89+5});
                bead(m,gold,{s*49,13.5f,t*91},{1,1,.67f},6,3);
            }
        }
        if (part) continue;
        const Mat slab=a*move({0,0,-8});
        m.put(slab);
        patch(m,detail(l,58,22,10),detail(l,6,4,2),[&](float u,float v){
            const float s=sin(tau*u), c=cos(tau*u), f=1/std::pow(sq(sq(s))+sq(sq(c)),.25f);
            float r=f*(.97f+.031f*sin(17*u*tau+k)+.014f*sin(27*u*tau)-.1f*ease((v-.57f)*3));
            return V3{43*r*s,6+10*v+sin(37*u)*v,76*r*c};
        },[](float,float v,V3){return Paint{0xd4c3a4,.84f,0,STONE,.55f+.45f*v};});
        const int n=detail(l,58,22,10);
        const uint32_t start=uint32_t(m.v.size()-n-1);
        const auto mid=m.with({0xe9dfc9,.84f,0,STONE}).vertex({0,16,0},{0,1,0});
        for (int i=0;i<n;++i) m.tri(start+i,start+i+1,mid);
        sole(m,slab,l);
        if (!l) {
            m.put(slab);
            for (int j=0;j<57;++j) {
                const float x=(j%2?-1:1)*(21+13*grain(j)), z=125*grain(67+j)-62;
                const float r=.24f+grain(j+156);
                m.with({0xa29077,.91f,0,STONE}).quad({x-r,16.22f,z},{x,16.7f,z+r},{x+r,16.51f,z},{x,16.65f,z-r});
            }
        }
        if (k && l<2) {
            shell(m,slab*move({24,16,20}),9.6f,l);
            shell(m,slab*move({-25,16,-48})*ry(2),6,l);
        }
    }
}
void cast_pose(const Look& l,Pose* p) { p[1].shown=l.visits>=3; }
