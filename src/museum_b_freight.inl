// The waybill and ten port marks share one sheet. Town year 1997.
void freight(paint::Canvas& c,bool) {
    const uint32_t blue=0xff233646, red=0xffa52b1a;
    const wchar_t* serif=L"Times New Roman";
    c.box(0,0,1024,504,0xfff5dfad);
    c.frame(19,16,986,466,blue,6);
    c.text(L"PRIVATE  /  BONDED",serif,45,blue,48,33,700,paint::Canvas::LEFT,true);
    c.text(L"17  -  C",serif,37,red,760,35,200,paint::Canvas::RIGHT,true);
    for (int y:{218,332,432}) c.line(50,float(y),946,float(y),0x90304554,2);
    c.turn(-3,320,218);
    c.text(L"Lara Croft",L"Segoe Script",99,blue,58,82,745,paint::Canvas::LEFT,true);
    c.text(L"Croft Manor",L"Segoe Script",74,blue,101,228,707);
    c.text(L"England",L"Segoe Script",74,blue,220,336,570);
    c.turn(-16,812,285);
    c.ring(812,285,144,red,9);
    c.ring(812,285,130,red,3);
    c.text(L"DOVER",serif,50,red,670,191,284,paint::Canvas::CENTRE,true);
    c.box(648,246,328,78,red);
    c.text(L"9  MAY  1998",serif,49,0xffffd798,650,251,324,paint::Canvas::CENTRE,true);
    c.text(L"PAID",serif,46,red,670,328,284,paint::Canvas::CENTRE,true);
    c.turn(0,0,0);
    const wchar_t* port[]={L"SUVA",L"ADEN",L"GOA",L"PORT SAID",L"COLON",L"LISBON",L"TRIESTE",L"JAFFA",L"MACAO",L"CALLAO"};
    for (int j=0;j<10;j++) {
        float x=205.f*(j%5),y=j<5?520.f:772.f;
        uint32_t col=j%3==1?red:blue;
        c.box(x+4,y+5,193,227,j%3?0xffdeb472:0xffc4c6ae);
        c.frame(x+10,y+12,181,213,col,4);
        c.text(port[j],serif,j==3?28.f:37.f,col,x+13,y+16,175,paint::Canvas::CENTRE,true);
        if (j%2) {
            c.ring(x+100,y+121,51,col,5);
            c.line(x+100,y+73,x+100,y+146,col,8);
            c.line(x+77,y+94,x+123,y+94,col,7);
            c.ring(x+100,y+113,33,col,8,14,152);
        } else {
            c.box(x+14,y+70,172,91,col);
            c.shape({x+37,y+133,x+166,y+133,x+147,y+150,x+54,y+150},0xffffdb92);
            c.shape({x+98,y+76,x+98,y+126,x+42,y+126},0xffffdb92);
            c.shape({x+104,y+86,x+104,y+125,x+145,y+125},0xffffdb92);
        }
        c.text(j%2?L"TRANSIT":L"CUSTOMS",serif,29,col,x+10,y+176,178,paint::Canvas::CENTRE,true);
    }
    for (int i=0;i<5800;i++) {
        float x=grain(i)*1024,y=grain(i+83)*1024;
        c.line(x,y,x+grain(i+62)*9,y-2,0x36dbb885,1+grain(i+77)*3);
    }
    c.speckle(41,.19f);
}
void chain(Mesh& m,V3 start,V3 end,int count,int l,float sag) {
    auto at=[&](float t){return lerp(start,end,t)+V3{0,-4*t*(1-t)*sag,0};};
    if (l==2) {strip(m,iron,{start,at(.5f),end},5,4);return;}
    for (int j=0;j<count;j++) {
        float t=(j+.5f)/count;
        const V3 d=unit(at(t+.01f)-at(t-.01f)), a=unit(cross(d,abs(d.z)>.9f?V3{0,1,0}:V3{0,0,1})), b=cross(d,a);
        const float roll=(j%2?1.07f:-.53f)+.28f*grain(j), r=kit::length(at(t+.5f/count)-at(t-.5f/count))*.5f+5;
        const V3 up=a*cos(roll)+b*sin(roll);
        vector<V3> path;
        const int steps=l?6:10;
        for (int k=0;k<=steps;k++) path.push_back(at(t)+d*(cos(tau*k/steps)*r)+up*(sin(tau*k/steps)*8));
        strip(m,{0xc0b09a,.32f,.83f,CAST},path,2.65f,l?3:5);
    }
}
void crate_make(int part,int l,Mesh& m) {
    if (part>=2) {
        if (l==2) return;
        for (int i=0;i<(l?9:36);++i) {
            int j=part*50+i;
            const float x=grain(j)*56-28,y=grain(j+62)*18,r=.33f+1.27f*sq(grain(j+6));
            m.with({0xe5cba0,.98f,0,STONE}).quad({x,y,0},{x+r,y,-r},{x+1,y+r,0},{x-r,y,r});
        }
        return;
    }
    if (part==1) {
        m.with(iron).tube({{-14,0,0},{-14,19,0},{-11,26,0},{-6,30,0},{5,30,0},{12,25,0},{14,18,0},{14,0,0}},4,l?6:12);
        m.with(bronze).plate(-23,-42,23,3,-9,9,9,2,l?1:4,true);
        if (l==2) return;
        m.with(gold).plate(-20,-39,20,0,9,11,7,1,l?1:3);
        m.with(soot).quad({-4,-31,11.3f},{4,-31,11.3f},{1,-16,11.3f},{-1,-16,11.3f});
        bead(m,soot,{0,-15,11.3f},{4.8f,4.8f,.36f},12,4);
        if (!l) {
            for (float x:{-14.f,14.f}) for (float y:{-6.f,-33.f}) {
                bead(m,bronze,{x,y,11},{1.65f,1.65f,1.32f},8,4);
            }
            m.put(move({0,-15,11.2f})*rx(pi*.5f));
            ring(m,bronze,0,7,.8f,21,5);
            m.put({});
            for (float s:{-1.f,1.f}) {
                strip(m,bronze,{{s*6,-19,11},{s*7,-31,11},{s*5,-34,11},{0,-34,11}},.72f,6);
                strip(m,iron,{{s*14,2,0},{s*14,6,0}},5.1f,9);
            }
        }
        return;
    }
    const Paint wood{0xb77c46,.61f,0,WOOD}, edge{0xab663a,.47f,0,WOOD}, band{0x66584b,.49f,.72f,CAST};
    block(m,soot,{-251,12,-147},{251,304,147});
    if (l==2) block(m,wood,{-259,18,-158},{259,325,158});
    for (float s:{-1.f,1.f}) {
        block(m,edge,{s*190-21,0,-154},{s*190+21,23,154},l?0.f:2.f);
        m.put(ry(s>0?0:pi));
        for (int i=0;i<(l==2?0:5);++i) {
            const float h=19+54.f*i;
            Paint plank=wood;
            plank.rgb=mix(0xb17643,0xe6ad69,grain(i+9));
            block(m,plank,{-259,h,145},{259,h+52.5f,158},l?0.f:2.2f);
            if (!l) {
                // Shadows under the rails and chipped lips of the planks.
                for (float x:{-230.f,-133.f,133.f,230.f}) {
                    m.with(shade(plank,.47f)).sheet(x-13,h+1,x+13,h+51,158.16f);
                }
                for (int k=0;k<23;++k) {
                    int j=k+i*31;
                    float x=grain(j+3)*448-234, y=h+1+grain(j)*50, len=7+grain(j+47)*37;
                    m.with({k%2?0x683615u:0xf4c78au,.7f}).quad({x,y,158.3f},{x+len,y+.44f,158.3f},
                        {x+len*.55f,y+.67f,158.3f},{x+3,y+.88f,158.3f});
                }
            }
            m.put(ry(s*pi*.5f));
            block(m,plank,{-148,h,247},{148,h+53,259},l?0.f:1.f);
            m.put(ry(s>0?0:pi));
        }
        block(m,edge,{-260,288,140},{260,317,159},l?0.f:2.f);
        for (float x:{-239.f,239.f,-133.f,133.f}) {
            const float w=abs(x)>200?21.f:10.f;
            block(m,band,{x-w,16,158},{x+w,318,163},l?0.f:1.5f);
            if (l<2) for (int i=0;i<6;++i) {
                const float y=39+i*52.f;
                m.put(ry(s>0?0:pi)*move({x,y,162})*rx(pi*.5f));
                m.with({0xb69e80,.38f,.84f,CAST}).lathe({{5,0},{4,3},{0,4}},l?3:7);
            }
            m.put(ry(s>0?0:pi));
        }
        block(m,band,{-260,20,157},{260,33,161});
        block(m,band,{-260,277,157},{260,294,162});
        m.put(ry(s*pi*.5f));
        for (float x:{-139.f,139.f}) block(m,band,{x-19,15,259},{x+19,322,264});
        block(m,band,{-158,280,259},{158,320,263});
        if (l<2) {
            strip(m,iron,{{-54,207,260},{-52,171,280},{-40,163,280},{40,163,280},{52,171,280},{54,207,260}},5,l?5:9);
            for (float x:{-54.f,54.f}) block(m,band,{x-13,186,259},{x+13,216,265});
        }
        m.put({});
    }
    for (int i=0;i<(l==2?0:6);++i) block(m,wood,{-259,308,-158+i*53.f},{259,325,-106+i*53.f},l?0.f:2.f);
    for (float x:{-239.f,239.f,-133.f,133.f}) {
        const float w=abs(x)>200?21.f:10.f;
        block(m,band,{x-w,317,-163},{x+w,330,163},l?0.f:2.f);
    }
    for (float s:{-1.f,1.f}) {
        chain(m,{s*189,327,172},{s*8,195,178},10,l,26);
        chain(m,{s*189,333,-146},{s*189,333,172},13,l,0);
        if (!l) {
            chain(m,{s*189,340,161},{s*189,313,178},1,l,0);
        }
        if (!l) {
            strip(m,iron,{{s*182,321,-141},{s*182,344,-141},{s*197,344,-141},{s*197,321,-141}},3,6);
            for (float x:{-239.f,239.f,-133.f,133.f}) {
                m.put(move({x,330,123*s}));
                m.with(iron).lathe({{5,0},{4,2},{0,3}},7);
                m.put({});
            }
        }
    }
    block(m,band,{-17,174,159},{17,323,165},l?0.f:2.f);
    strip(m,iron,{{0,212,164},{0,210,186},{0,194,189},{0,182,163}},4,7);
    m.put(move({64,99,159})*rz(.067f));
    block(m,soot,{-58,-29,-1},{58,29,0});
    m.with(ink).sheet(-58,-29,58,29,.4f,0,0,1,.49f);
    if (l==2) return;
    if (!l) {
        for (float x:{-54.f,54.f}) for (float y:{-25.f,25.f})
            bead(m,iron,{x,y,.73f},{1.5f,1.5f,1.03f},7,3);
        m.put({});
        for (float x:{-239.f,239.f,-133.f,133.f}) {
            float w=abs(x)>200?21.f:10.f;
            for (float s:{-1.f,1.f}) {
                float z=x+s*(w-1.5f);
                for (int j=0;j<8;++j) {
                    float y=23+35.f*j+grain(j)*11;
                    m.with({0xbf9674,.49f,.52f,CAST}).sheet(z-.48f,y,z+.5f,y+17,163.05f);
                }
            }
        }
    }
    for (int j=0;j<10;++j) {
        const float u=(j%5)*205.f/1024,v=(j<5?520.f:772.f)/1024;
        const Mat a=j<4 ? move({-94+47.f*(j%2),86+64.f*(j/2),159+.3f*j}) :
            j<6 ? move({181,103+76.f*(j-4),159}) : ry((j<8?1:-1)*pi*.5f)*move({j%2?67.f:-41.f,90+26.f*(j%2),260});
        m.put(a*rz(.36f*(grain(j+30)-.5f))).with(ink).sheet(-23,-27,23,27,0,u,v,u+.195f,v+.235f);
    }
}
void crate_pose(const Look& l,Pose* p) {
    static Visit v;
    const float prev=v.last;
    const bool fresh=v.start(l);
    const int cycle=int(l.time/73);
    const float strike=73*cycle+14+31*grain(cycle+l.visits*23);
    const float t=l.time-strike;
    if (!fresh && prev<strike && t>=0 && t<.13f && l.away<2200)
        l.ear("crate_knock",.63f*sat(1-l.away/2500),.93f+.11f*grain(cycle+32));
    const float a=t<0?0:std::exp(-5*t)*sin(t*24);
    p[1].at=move({0,173,184})*rz(.13f*a)*rx(-.18f*a);
    for (int i=0;i<4;++i) {
        const float q=(t-.036f*i)/(.72f+.46f*grain(cycle+i));
        Pose& dust=p[2+i];
        dust.shown=q>0 && q<1;
        if (dust.shown) dust.at=move({(i-1.5f)*101+q*17,317-260*q*q,167+21*q})*scale(1+q, .2f+2*q,1)*scale(1-ease((q-.68f)/.32f));
    }
}
