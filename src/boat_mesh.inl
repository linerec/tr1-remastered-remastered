// Hull stations: forward, half breadth at rail, sheer, chine and keel.
struct Station { float z,w,y,c,k; };
constexpr Station lines[]={
    {-3.7f,.97f,.68f,-.13f,-.34f},{-3.35f,1,.7f,-.13f,-.36f},{-2.7f,1.04f,.72f,-.13f,-.39f},
    {-1.9f,1.08f,.74f,-.14f,-.42f},{-1.15f,1.1f,.75f,-.14f,-.44f},{-.42f,1.1f,.76f,-.14f,-.45f},
    {.35f,1.095f,.77f,-.12f,-.46f},{1.15f,1.04f,.79f,-.09f,-.46f},{1.52f,.986f,.81f,-.056f,-.44f},
    {2,.89f,.84f,-.02f,-.41f},{2.5f,.735f,.88f,.045f,-.35f},{2.95f,.535f,.93f,.13f,-.19f},
    {3.32f,.314f,.975f,.25f,.085f},{3.58f,.119f,1,.47f,.39f},{3.7f,.014f,1.02f,.81f,.8f}
};
enum Finish { Plank=1,Veneer,Metal,Ivory,Leather,Rubber,Bronze,Glass,Canvas,Port,Star,White,
              Bilge,Crate,Shadow,Froth,Spray,Pool,Stripe,Grip,CanvasSeam };
struct Vertex { Point p; float paint; };
struct Mesh {
    std::vector<Vertex> v;
    void tri(Point a,Point b,Point c,float m) { v.push_back({a,m}); v.push_back({b,m}); v.push_back({c,m}); }
    void quad(Point a,Point b,Point c,Point d,float m) { tri(a,b,c,m); tri(a,c,d,m); }
    void box(float x,float y,float z,float w,float h,float l,float m) {
        w*=.5f; h*=.5f; l*=.5f;
        for(float sign:{-1.f,1.f}) {
            float X=x+sign*w,Y=y+sign*h,Z=z+sign*l;
            quad({X,y-h,z-l},{X,y+h,z-l},{X,y+h,z+l},{X,y-h,z+l},m);
            quad({x-w,Y,z-l},{x+w,Y,z-l},{x+w,Y,z+l},{x-w,Y,z+l},m);
            quad({x-w,y-h,Z},{x+w,y-h,Z},{x+w,y+h,Z},{x-w,y+h,Z},m);
        }
    }
    void rod(Point a,Point b,float radius,float m,int count=9) {
        float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z,r=std::sqrt(x*x+y*y+z*z);
        if(r<.00001f) return;
        x/=r;y/=r;z/=r;
        float d=std::hypot(x,z);
        float u=d<.001f?1:z/d,w=d<.001f?0:-x/d;
        Point l={},h={};
        for(int i=0;i<=count;++i) {
            float s=radius*sinf(i*6.2831853f/count),c=radius*cosf(i*6.2831853f/count);
            float dx=c*u+s*y*w,dy=s*(z*u-x*w),dz=c*w-s*y*u;
            Point p={a.x+dx,a.y+dy,a.z+dz},q={b.x+dx,b.y+dy,b.z+dz};
            if(i) { quad(l,p,q,h,m); tri(l,p,a,m); tri(h,q,b,m); }
            l=p;h=q;
        }
    }
    void name(float high,float z,float scale=1) {
        const char* letters[]={"75557","72222","55755","74747","75765","00000","55755","25755","44447","74744"};
        for(int i=0;i<10;++i) for(int j=0;j<5;++j) for(int k=0;k<3;++k)
            if((letters[i][j]-'0')&(4>>k)) box((i*4+k-19)*.032f*scale,high-j*.032f*scale,z,.0321f*scale,.0321f*scale,.009f,Ivory);
    }
    void shell() {
        for(int i=1;i<15;++i) {
            auto a=lines[i-1],b=lines[i];
            float inside=i>=3 && i<=4?.86f:i>=6 && i<=8?.88f:0;
            for(float side:{-1.f,1.f}) {
                auto rail=[&](Station t,float y) { return Point{side*t.w,t.y+y,t.z}; };
                auto chine=[&](Station t) { return Point{side*t.w*(.93f-.25f*clamp(t.z/3.6f)),t.c,t.z}; };
                auto rim=[&](Station t){ return Point{side*inside,t.y+.035f,t.z}; };
                Point p=rail(a,0),q=rail(b,0),u=chine(a),v1=chine(b);
                quad(p,q,v1,u,Veneer);
                quad(u,v1,{0,b.k,b.z},{0,a.k,a.z},Bilge);
                rod(p,q,.026f,Metal);
                rod(rail(a,-.059f),rail(b,-.059f),.011f,Ivory);
                rod(u,v1,.022f,Stripe);
                quad(p,q,rim(b),rim(a),Plank);
                if(inside) {
                    rod(rim(a),rim(b),.028f,Ivory);
                    quad(rim(a),rim(b),{side*inside,.14f,b.z},{side*inside,.14f,a.z},Leather);
                }
            }
        }
        for(int i:{2,4,5,8}) {
            auto t=lines[i];
            box(0,(t.y+.18f)*.5f,t.z,1.78f,t.y-.11f,.045f,Veneer);
        }
        quad({-.97f,.68f,-3.7f},{.97f,.68f,-3.7f},{.903f,-.13f,-3.7f},{-.903f,-.13f,-3.7f},Veneer);
        tri({-.903f,-.13f,-3.7f},{.903f,-.13f,-3.7f},{0,-.34f,-3.7f},Bilge);
        rod({-.97f,.68f,-3.7f},{.97f,.68f,-3.7f},.024f,Metal);
        for(int i=11;i<15;i++) rod({0,lines[i-1].k,lines[i-1].z},{0,lines[i].k,lines[i].z},.037f,Metal);
        rod({0,.79f,3.7f},{0,1.04f,3.7f},.031f,Metal);
        name(.525f,-3.71f);
        for(float x:{-.59f,.59f}) {
            rod({x,.093f,-3.7f},{x,.093f,-3.87f},.082f,Metal,16);
            rod({x,.093f,-3.87f},{x,.093f,-3.875f},.067f,Rubber,16);
            rod({x,.14f,-3.73f},{x,.23f,-4.f},.021f,Metal);
            rod({x,.17f,-3.7f},{x,.32f,-3.7f},.018f,Metal);
            for(float z:{-3.06f,-.79f}) {
                float y=z<-2?.75f:.79f;
                box(x*.7f,y,z,.78f,.017f,.56f,Rubber);
                box(x*.7f,y+.011f,z,.756f,.016f,.535f,Plank);
                for(int i=-3;i<=3;i++) box(x*.7f+.048f*i,y+.022f,z,.024f,.009f,.27f,Metal);
            }
        }
        for(int i=0;i<3;++i) box(0,.25f,-3.78f-i*.102f,1.55f,.041f,.09f,Grip);
        box(0,.15f,-.6f,1.77f,.06f,4.3f,Grip);
        // Low split screen, bent back at the wings.
        for(float side:{-1.f,1.f}) {
            Point p={0,.85f,1.59f},t={0,1.295f,1.36f};
            for(int j=1;j<=8;++j) {
                float u=j/8.f,k=u*u*u*u;
                Point q={side*.959f*u,.831f,1.59f-.62f*k},h={side*.91f*u,1.295f-.118f*k,1.36f-.63f*k};
                quad(p,q,h,t,Glass);
                rod(p,q,.023f,Metal); rod(t,h,.018f,Metal);
                if(j==8) { rod(q,h,.019f,Metal); rod(h,{q.x,.81f,.36f},.016f,Metal); }
                if(j==1) rod(p,t,.014f,Metal);
                p=q; t=h;
            }
            float x=side*.43f;
            cushion(x,.51f,.36f,.747f,.68f);
            cushion(x,.81f,.001f,.72f,.163f,true);
            for(float z:{-3.32f,1.81f,2.87f}) {
                float y=z<0?.744f:z>2?.945f:.862f;
                float a=side*(z<0?.87f:z>2?.36f:.76f);
                rod({a,y,z},{a,y+.081f,z},.036f,Metal);
                rod({a,y+.081f,z-.084f},{a,y+.081f,z+.084f},.023f,Metal);
            }
        }
        cushion(0,.51f,-1.94f,1.67f,.78f);
        cushion(0,.79f,-2.45f,1.68f,.22f,true);
        box(0,.65f,1.275f,1.74f,.319f,.46f,Veneer);
        rod({-.87f,.816f,1.02f},{.87f,.816f,1.02f},.031f,Ivory);
        for(int j=0;j<5;++j) {
            float x=.075f+.165f*j;
            rod({x,.71f,1.04f},{x,.71f,1.01f},.074f,Metal);
            rod({x,.71f,1.008f},{x,.71f,1.001f},.059f,Rubber);
            rod({x,.71f,.998f},{x-.028f,.748f,.998f},.005f,Ivory);
        }
        Point hub={.43f,.956f,.714f};
        rod({.43f,.67f,1.17f},hub,.047f,Metal);
        auto wheel=[](int i) { float a=i*6.2831853f/36; return Point{.43f+.184f*cosf(a),.956f+.167f*sinf(a),.714f+.077f*sinf(a)}; };
        for(int i=0;i<36;++i) {
            rod(wheel(i),wheel(i+1),.019f,Veneer,8);
            if(i%12==0) rod(hub,wheel(i),.012f,Metal);
        }
        box(.796f,.558f,.49f,.14f,.37f,.38f,Leather);
        rod({.76f,.68f,.53f},{.75f,.80f,.58f},.016f,Metal);
        rod({.72f,.80f,.58f},{.79f,.80f,.58f},.034f,Rubber);
        rod({0,.96f,3.13f},{0,1.085f,3.13f},.074f,Metal);
        for(float x:{-.041f,.041f}) rod({x,1.041f,3.13f},{x,1.094f,3.13f},.046f,x<0?float(Port):float(Star));
        rod({-.86f,.74f,-3.18f},{-.86f,1.25f,-3.18f},.014f,Metal);
        rod({-.86f,1.22f,-3.18f},{-.86f,1.304f,-3.18f},.042f,White);
    }
    void cushion(float x,float y,float z,float breadth,float depth,bool back=false) {
        // Padded flutes with recessed stitching and ivory piping.
        int flutes=breadth>1?15:7;
        float w=breadth/flutes,span=back?.236f:depth*.47f;
        float thick=back?depth*.46f:.067f;
        auto pad=[&](float a,float b,float h) {
            return back?Point{x+a,y+b,z+h-.112f*b}:Point{x+a,y+h,z+b};
        };
        for(int i=0;i<flutes;++i) {
            float start=-breadth*.5f+i*w;
            for(int j=0;j<4;++j) {
                auto p=[&](int k,float u,float sign) {
                    float q=k*.25f;
                    return pad(start+w*q,u*span,sign*(thick+.021f*sinf(3.14159265f*q)));
                };
                for(float side:{-1.f,1.f}) {
                    quad(p(j,-1,side),p(j+1,-1,side),p(j+1,1,side),p(j,1,side),Ivory);
                    quad(p(j,side,-1),p(j+1,side,-1),p(j+1,side,1),p(j,side,1),Leather);
                }
            }
            for(float side:{-1.f,1.f})
                rod(pad(start,-span,side*thick),pad(start,span,side*thick),.0035f,Leather,5);
        }
        for(float side:{-1.f,1.f}) {
            float a=side*breadth*.5f;
            quad(pad(a,-span,-thick),pad(a,-span,thick),pad(a,span,thick),pad(a,span,-thick),Leather);
            for(float sign:{-1.f,1.f}) {
                rod(pad(a,-span,sign*thick),pad(a,span,sign*thick),.014f,Ivory,7);
                rod(pad(-breadth*.5f,side*span,sign*thick),pad(breadth*.5f,side*span,sign*thick),.014f,Ivory,7);
            }
        }
    }
    void tarp() {
        name(.81f,-3.013f,.68f);
        for(int i=-6;i<6;++i) {
            float z=i*.5f;
            for(float side:{-1.f,1.f}) {
                auto ridge=[](float u){return Point{0,1.59f-.057f*(u-.44f)*(u-.44f),u};};
                Point p={side*1.08f,.57f,z},q={side*1.08f,.57f,z+.5f};
                if(z>1.5f) p.x*=1-(z-1.5f)*.31f;
                if(z>1) q.x*=1-(z-1)*.31f;
                quad(p,q,ridge(z+.5f),ridge(z),Canvas);
                rod(p,ridge(z),.013f,CanvasSeam,5);
            }
        }
        for(float z:{-3.f,3.f}) {
            float w=z<0?1.08f:.58f;
            tri({-w,.57f,z},{w,.57f,z},{0,1.59f-.057f*(z-.44f)*(z-.44f),z},Canvas);
        }
    }
    void cargo() {
        for(float x:{-.404f,.404f}) {
            box(x,.827f,-1.94f,.765f,.448f,.73f,Crate);
            for(float z:{-2.3f,-1.58f}) for(int j=0;j<4;++j)
                box(x,.662f+j*.111f,z,.776f,.095f,.049f,Plank);
            for(float u:{-.27f,.27f}) {
                box(x+u,1.066f,-1.94f,.057f,.025f,.81f,Rubber);
                for(float z:{-2.33f,-1.55f}) box(x+u,.84f,z,.057f,.47f,.02f,Rubber);
            }
            for(int i=0;i<4;++i) for(int k=0;k<2;++k)
                rod({x-.272f+i*.18f,1.054f,-2.1f+k*.33f},{x-.272f+i*.18f,1.155f,-2.1f+k*.33f},.065f,Bronze,10);
        }
    }
};
