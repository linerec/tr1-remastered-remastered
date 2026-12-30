// A washed black pebble. Keep the middle of the handkerchief pressed flat.
void stone_make(int part,int l,Mesh& m) {
    if (part) {
        patch(m,detail(l,48,28,12),detail(l,10,6,3),[](float u,float v){
            return V3{27*v*sin(tau*u),5.16f,v*31*cos(tau*u)+19*v};
        },[](float,float v,V3 p){
            const float fade=ease((v-.69f)/.31f);
            return shade(silk,.018f+.982f*fade*ease((kit::length(p)-12)/13));
        });
        return;
    }
    const auto cloth=[](float u,float v) {
        const float x=(u-.5f)*236, z=(.5f-v)*207;
        const float f=ease((std::max(abs(x),abs(z)*1.118f)-102)/19);
        const float waves=sin(x*.14f+.047f*z)+.58f*sin(z*.32f-.04f*x)+.57f*cos(z*.07f+x*.06f);
        return V3{x+f*waves*1.6f,5+f*(4+2.7f*waves+3*sq(sin(z*.14f+x*.08f))),z+f*(1.8f*waves+4*sin(x*.049f))};
    };
    const int w=detail(l,56,27,11);
    patch(m,w,w,cloth,[](float,float,V3 p){
        const float f=ease((kit::length(p)-11)/14);
        return shade(silk,(.06f+.94f*f)*(.91f+.09f*sat((p.y-3)/2)));
    },false);
    if (l<2) for (int k=0;k<4;++k) {
        const auto edge=[&](float t,float r){return k<2?cloth(t,k==0?r:1-r):cloth(k==2?r:1-r,t);};
        skin(m,w,1,[&](float t,float f){ V3 p=edge(t,0); p.y+=f*(3.1f-p.y); return p; },shade(silk,.67f),false);
        for (int i=0;i<(l?1:2);++i) skin(m,w,1,[&](float t,float f){
            return edge(t,.026f+.014f*i+f*(i?.004f:.009f))+V3{0,.44f,0};
        },{0x48656c,.89f,0,kit::CLOTH},false);
    }
    const int n=detail(l,64,35,16);
    const auto pebble=[](float u,float v){
        const float a=tau*u, h=(v-.5f)*pi, r=cos(h)*(1+.05f*sin(3*a+2*v)+.029f*sin(5*a-6*v))*1.02f;
        return V3{28*r*sin(a)+4*sin(h),std::max(5.1f,23+21*sin(h)+r*(3*cos(a)-2*sin(a))),23*r*cos(a)};
    };
    patch(m,n,detail(l,29,17,9),pebble,[](float u,float v,V3 p){
        const float s = .5f+.5f*sin(u*tau*6+v*4);
        const float vein=bell((p.x+9+3*sin(p.z*.14f)+p.y*.21f)/.84f);
        return Paint{mix(0x111722,0xa5b1a6,.055f*s+.41f*vein),.093f+.04f*s,.21f,kit::PLAIN,.3f+.7f*sat((p.y-6)/12)};
    });
    if (!l) {
        for (int i=0;i<2;++i) {
            vector<V3> vein;
            for (int j=0;j<=31;++j) {
                float t=j/31.f, u=.88f+.06f*t+.007f*sin(t*15)+.004f*grain(j);
                if (i) u+=.106f*ease((t-.27f)*1.4f);
                vein.push_back(pebble(u,(i?.49f:.27f)+t*(i?.28f:.6f)));
            }
            strip(m,{0x766e60,.28f,.26f},vein,i?.085f:.18f,4);
        }
        for (int k=0;k<4;++k) for (int j=0;j<102;++j) {
            const auto needle=[&](float t,float f) {
                return (k<2?cloth(t,k==0?f:1-f):cloth(k==2?f:1-f,t))+V3{0,.47f,0};
            };
            const float t=j/102.f;
            m.with({0xd9cdb1,.74f,0,kit::CLOTH}).quad(needle(t,.013f),needle(t+.007f,.013f),
                needle(t+.007f,.017f),needle(t,.017f));
        }
    }
}
void stone_pose(const Look& l,Pose* p) {
    static Visit v;
    static float a=pi*.5f, reach=1.52f;
    if (v.start(l)) { a=pi*.5f; reach=1.52f; }
    // The counter lamp is due right in this stand's frame.
    const float near=ease((840-l.away)/570), f=1-std::exp(-3.2f*l.dt);
    float d=std::remainder(std::atan2(l.her.x,l.her.z)-pi*.5f,tau);
    if (abs(d)>pi-.01f) d=-pi;
    const float turn=pi*.5f+d*near;
    a=std::remainder(a+f*std::remainder(turn-a,tau),tau);
    reach+=f*(1.52f+.4f*near-reach);
    p[1].at=ry(a)*scale(1,1,reach);
}
