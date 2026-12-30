#pragma once
#include "dagger_play_cut.h"
#include "dagger_play_fiddle.h"

namespace trmod { namespace silk {
// Local x is the puppeteer's right, y up from the bottom hem, z back towards the wick.
struct V {
    float x,y,z;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(float s) const { return {x*s,y*s,z*s}; }
};
inline V at(Point p,float z) { return {p.x,p.y,z}; }
struct Corner { V p; float u,v,layer,blur,dye; };
constexpr int capacity=90000;
struct Stage {
    Corner data[capacity];
    int n=0,opaque=0,h=0;
    bool back=true;
    float t=0,power=1;
    float beat=-1,tall=1;                    // of whoever fiddles: how far round, how large. -1: nobody there
    Picture q;
    enum { wood=0x793923,black=0x291618,gilt=0xe49939,ruby=0x982727,bamboo=0xbc7436,
           cream=0xfbd081,green=0x19504a,lit=0xffed94 };
    void quad(V a,V b,V c,V d,int colour,int layer=-1,float blur=0) {
        if (n+6>capacity) return;
        auto push=[&](V p,float u,float v) { data[n++]={p,u,v,float(layer),blur,float(colour)}; };
        push(a,0,0); push(b,1,0); push(c,1,1); push(a,0,0); push(c,1,1); push(d,0,1);
    }
    void box(V p,float w,float y,float z,int colour) {
        V a=p-V{w,y,z}*.5f,b=a+V{w,0,0},c=b+V{0,y,0},d=a+V{0,y,0},k{0,0,z};
        quad(a,b,c,d,colour); quad(a+k,b+k,c+k,d+k,colour);
        quad(a,a+k,d+k,d,colour); quad(b,b+k,c+k,c,colour);
        quad(c,d,d+k,c+k,colour); quad(a,b,b+k,a+k,colour);
    }
    void line(V a,V b,float w,int dye) {
        V d=b-a;
        const float r=.5f*w/std::sqrt(.000001f+d.x*d.x+d.y*d.y);
        V side{d.y*r,-d.x*r,0};
        quad(a-side,a+side,b+side,b-side,dye);
        V k{0,0,w*.5f};
        quad(a-k,a+k,b+k,b-k,dye);
    }
    void slab(V p,V a,V b,V c,int dye) {      // round its middle, by three half edges
        const V e[8]={p-a-b-c,p+a-b-c,p+a+b-c,p-a+b-c,p-a-b+c,p+a-b+c,p+a+b+c,p-a+b+c};
        static constexpr int sides[6][4]={{0,1,2,3},{4,5,6,7},{0,1,5,4},{3,2,6,7},{1,2,6,5},{0,3,7,4}};
        for (const auto& f : sides)
            quad(e[f[0]],e[f[1]],e[f[2]],e[f[3]],dye);
    }
    // The violin lies between her chin and her left hand, the bow goes from her right hand across its strings: both follow the
    // figure's own hands, however she moves them.
    void violin() {
        const float turn=std::fmod(beat,float(fiddle_rows-1));
        const int i=(std::min)(int(turn),fiddle_rows-2);
        const float f=turn-i;
        const auto hand=[&](int k) {
            const auto at_=[&](int j) { return (fiddle_hands[i][k+j]*(1-f)+fiddle_hands[i+1][k+j]*f)*.001f*tall; };
            return V{-2.55f+at_(2),at_(1)-sill,28.67f-screen-at_(0)};
        };
        const auto dot=[](V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; };
        const auto cross=[](V a,V b) { return V{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; };
        const auto one=[&](V a) { return a*(1/std::sqrt(dot(a,a)+1e-9f)); };
        const V tail=hand(0),neck=hand(3)+V{0,.018f,0},fist=hand(6);
        const V d=one(neck-tail);
        V side=one(cross({0,1,0},d));
        if (dot(fist-tail,side)<0) side=side*-1;
        V top=cross(d,side); if (top.y<0) top=top*-1;
        top=one(top*.94f+side*.34f);
        side=one(side-top*dot(side,top));
        const auto on=[&](float s,float a,float h) { return tail+d*s+side*a+top*(h-.022f); };
        const auto part=[&](float s0,float s1,float a,float h,float wide,float thick,int dye) {
            slab(on(.5f*(s0+s1),a,h),d*(.5f*(s1-s0)),side*wide,top*thick,dye);
        };
        constexpr float edge[][2]={{0,.035f},{.012f,.064f},{.05f,.098f},{.09f,.104f},{.13f,.090f},{.165f,.060f},{.20f,.055f},
            {.23f,.066f},{.27f,.083f},{.305f,.082f},{.335f,.060f},{.355f,.022f}};
        for (int j=0;j+1<int(std::size(edge));++j) {
            const float s=edge[j][0],e=edge[j+1][0],w=edge[j][1],x=edge[j+1][1];
            const float swell=.012f*std::sin(3.14f*s/.355f),after=.012f*std::sin(3.14f*e/.355f);
            for (float k : {-1.f,1.f}) {
                quad(on(s,0,.016f+swell),on(s,k*w,.016f),on(e,k*x,.016f),on(e,0,.016f+after),0xa9581e);
                quad(on(s,0,-.016f-swell),on(s,k*w,-.016f),on(e,k*x,-.016f),on(e,0,-.016f-after),0x7c3814);
                quad(on(s,k*w,.016f),on(s,k*w*.96f,-.016f),on(e,k*x*.96f,-.016f),on(e,k*x,.016f),0x5c270f);
            }
        }
        for (float k : {-1.f,1.f}) part(.155f,.212f,k*.036f,.0255f,.0028f,.002f,0x1c100b);
        part(.345f,.49f,0,.008f,.012f,.010f,0x86451c);
        part(.215f,.49f,0,.030f,.0145f,.003f,0x1b1412);
        part(.012f,.125f,0,.031f,.014f,.003f,0x1b1412);
        part(.004f,.055f,-.052f,.024f,.032f,.006f,0x1b1412);
        part(.49f,.545f,0,.004f,.010f,.011f,0x86451c);
        part(.545f,.585f,0,-.004f,.014f,.015f,0x74380f);
        for (int j=0;j<4;++j) part(.500f+.011f*j,.505f+.011f*j,j&1?.026f:-.026f,.006f,.016f,.003f,0x1b1412);
        part(.183f,.187f,0,.040f,.020f,.013f,0xdcb67e);
        for (float k : {-.007f,.007f}) {
            const V a=on(.12f,k,.034f),b=on(.185f,k,.055f),c=on(.49f,k*.7f,.034f),w=side*.0016f;
            quad(a-w,a+w,b+w,b-w,0xd8cba9); quad(b-w,b+w,c+w,c-w,0xd8cba9);
        }
        // the bow's hair lies on the strings a hand's breadth from the bridge
        const V grip=fist-V{0,.010f,0},b=one(on(.212f,0,.074f)-grip),n=one(top-b*dot(top,b)),w=cross(b,n);
        slab(grip+b*.325f,b*.365f,n*.0042f,w*.0042f,0x612813);
        slab(grip+b*.335f-n*.019f,b*.335f,n*.0011f,w*.0052f,0xf1e8d6);
        slab(grip+b*.012f-n*.011f,b*.024f,n*.011f,w*.0062f,0x1b1412);
        slab(grip+b*.683f-n*.010f,b*.008f,n*.012f,w*.0045f,0xe9ddc4);
    }
    void disc(V p,float r,int dye) {
        for (int i=0;i<24;++i) {
            const float a=i*.2617994f,b=a+.2617994f;
            quad(p,p+V{r*std::cos(a),r*std::sin(a),0},p+V{r*std::cos(b),r*std::sin(b),0},p,dye);
        }
    }
    void furniture(Wood k,float a,float b,float c,float w,float height,float width) {
        V p{-c,b-deck-sill,a-screen};
        if (k==Glass) {
            for(float side : {-.705f,.705f}) box(p+V{side,.76f,0},.055f,1.52f,.08f,gilt);
            box(p+V{0,1.045f,0},1.454f,.91f,.074f,wood);
            for(float y : {.62f,1.47f}) box(p+V{0,y,.036f},1.45f,.038f,.02f,gilt);
            return;
        }
        if (k==Wick) {
            box(p+V{0,.577f,0},.18f,1.154f,.18f,wood);
            lamp(p+V{0,1.154f,0});
            return;
        }
        if (k==Player || k==Music) return;
        if (k==Case) {
            box(p+V{0,.275f,0},width,height,w,wood);
            for(float s : {-1.f,1.f}) {
                box(p+V{.6f*s,.275f,0},.065f,.565f,.55f,black);
                box(p+V{.6f*s,.415f,.28f},.074f,.105f,.02f,gilt);
            }
            box(p+V{0,.43f,0},width+.01f,.023f,.56f,gilt);
            if (c<0 && h==Meeting) lamp(p+V{.37f,.56f,0});
        } else if (k==Foot) {
            box(p+V{0,.045f,0},width,height,w,wood);
            for(float s : {-1.f,1.f}) line(p+V{0,.06f,.43f*s},p+V{0,.56f,0},.045f,bamboo);
        } else if (k==Cloth || k==Mirror) {
            for(float s : {-1.f,1.f}) {
                V post=p+V{s*1.54f,0,0};
                box(post+V{0,height*.5f,0},.08f,height,w,k==Cloth?bamboo:green);
                for(int i=0;i<10;++i) box(post+V{0,.11f+.25f*i,0},.087f,.018f,w+.01f,gilt);
                float y=height-.04f-(s<0?1.88f:0);
                box(p+V{0,y,0},3.16f,.08f,w,gilt);
                if (k==Cloth) for (int i=0;i<60;++i) {
                    auto hem=[&](float x) {
                        return V{s*x,1.72f-.097f*std::sin(x*5.78f)-.032f*x,.062f+.013f*std::sin(x*41)};
                    };
                    V lo=hem(i*.025f),hi=hem((i+1)*.025f);
                    for(float face : {-1.f,1.f}) {
                        V l{lo.x,lo.y,lo.z*face},r{hi.x,hi.y,hi.z*face};
                        quad(l,r,{r.x,1.884f,r.z},{l.x,1.884f,l.z},i%6<2?0x751827:ruby);
                        line(l,r,.014f,gilt);
                        line(l,l+V{0,-.024f-(i%3)*.006f,0},.006f,gilt);
                    }
                }
            }
            if (k==Cloth) box(p+V{0,.33f,0},3,.59f,.032f,0x651d24);
            else box(p+V{0,2.88f,-.04f},3,1.82f,.06f,black);
        } else if (k==Rack) {
            for(float s : {-1.f,1.f}) box(p+V{.68f*s,1.34f,0},.04f,1.58f,.04f,bamboo);
            box(p+V{0,2.1f,0},1.41f,.024f,.034f,black);
            for(int i=-1;i<=1;++i) {
                V hook=p+V{.43f*i,2.1f,.02f};
                line(hook,hook+V{0,-.35f,0},.01f,gilt);
                disc(hook+V{0,-.35f,0},.017f,lit);
            }
            V bell=p+V{0,1.f,.17f};
            disc(bell,.295f,black); disc(bell+V{0,0,.005f},.28f,gilt); disc(bell+V{0,0,.011f},.211f,wood);
            disc(bell+V{0,0,.019f},.104f,gilt);
            V fiddle=p+V{.46f,.72f,.22f};
            disc(fiddle,.112f,black); disc(fiddle+V{0,0,.01f},.093f,cream);
            box(fiddle+V{0,.37f,0},.031f,.76f,.035f,wood);
            for(float s : {-1.f,1.f}) {
                line(fiddle+V{s*.009f,0,.02f},fiddle+V{s*.009f,.72f,.02f},.004f,cream);
                box(fiddle+V{0,.66f+.05f*s,0},.114f,.019f,.024f,gilt);
            }
        } else {
            auto bar=[&](float x,float y,float z,float dx,float dy,float dz,int col) {
                if(k==Fallen) box(p+V{x,.25f+z,.45f-y},dx,dz,dy,col);
                else box(p+V{x,y,z},dx,dy,dz,col);
            };
            const float r=k==Stool?.15f:.206f;
            for(float s : {-r,r}) for(float d : {-r,r}) bar(s,.21f,d,.034f,.42f,.034f,wood);
            bar(0,.414f,0,2*r+.064f,.066f,2*r+.062f,ruby);
            if(k!=Stool) {
                for(float s : {-r,r}) bar(s,.64f,-r,.035f,.47f,.04f,wood);
                bar(0,.767f,-r,.45f,.175f,.035f,green);
                bar(0,.865f,-r,.468f,.025f,.04f,gilt);
            }
            if (h==Stolen && k==Chair && c==seat(20) && a==row(20)) {
                V base=p+V{0,.019f,.22f};
                quad(base+V{-.086f,0,-.04f},base+V{.086f,0,-.04f},base+V{.086f,0,.04f},base+V{-.086f,0,.04f},0,Note);
            }
        }
    }
    void lamp(V p) {
        box(p+V{0,.12f,0},.2f,.24f,.2f,wood);
        box(p+V{0,.25f,0},.22f,.032f,.22f,gilt);
        box(p+V{0,.365f,0},.103f,.21f,.104f,power>.05f?lit:black);
        box(p+V{0,.48f,0},.156f,.038f,.156f,gilt);
        for(float i : {-.072f,.072f}) box(p+V{i,.37f,0},.012f,.25f,.013f,black);
    }
    void plate(Plate id,Point p,float w,float y,float angle,float gap,bool prop=false) {
        const float s=std::sin(angle),c=std::cos(angle);
        V a{w*c*.5f,w*s*.5f,0},b{-y*s*.5f,y*c*.5f,0};
        auto face=[&](V m,float f,int colour,float blur) {
            quad(m+(b-a)*f,m+(b+a)*f,m+(a-b)*f,m-(a+b)*f,colour,id,blur);
        };
        if(prop) { face(at(p,gap),0.999f,1,0); return; }
        if (power>.07f) {
            const float f=1.94f/(1.94f-gap);
            const Point center{1.63f,.88f},shadow=center+(p-center)*f;
            face(at(shadow,back?.015f:-.015f),f,2,.042f*(f-1));
        }
        if(back) face(at(p,gap),1,3,0);
    }
    void rod(Point p,int i,float z) {
        if (!back) return;
        Point g=q.grip(i%2);
        g.y-=sill;
        if(i>1) g={1.08f+.17f*(i-2),.61f};
        if (!q.live) g={i==3?-.85f:i?.86f:.18f,-.04f};
        V end=at(g,.49f);
        line(end,at(p,z),.008f,black);
        line(end+(end-at(p,z))*.09f,end,.016f,bamboo);
    }
    void dragon() {
        for(int i=links;i>0;--i) {
            Point d=q.body[i-1]-q.body[i];
            float r=.315f-.006f*i;
            plate(i==links ? Tail : Scale,q.body[i],r,.87f*r,std::atan2(d.y,d.x),q.gap+.006f);
            if (i==2 || i==7) plate(Talon,q.body[i]+Point{.04f,-.17f},.2f,.22f,.2f*q.swing,q.gap+.01f);
        }
        plate(Head,q.body[0],.49f*(q.act==2?q.flip:1.f),.412f,q.act==2?q.swing*.19f:0,q.gap+.017f);
        float pulse=.16f+.019f*std::sin(t*6.28f);
        plate(Heart,q.heart(),pulse,pulse,0,q.gap+.033f);
        if(q.act>=2) plate(Blade,q.heart()+Point{.046f,.064f},.096f,.167f,2.57f,q.gap+.038f);
        if (q.act==2 || !q.live) { rod(q.body[0],1,q.gap); rod(q.body[4],0,q.gap); }
        else rod(q.body[0],2,q.gap);
        rod(q.body[9],3,q.gap);
    }
    void person(Point p,bool monk,bool active) {
        float f=active?q.flip:-1.f,d=active?q.gap:.031f;
        float a=q.fallen?1.42f:active?q.swing*.32f-(monk?.22f:.81f)*q.reach*f:0;
        if(active && !monk) p.y-=q.reach*.091f;
        if(active && monk) d+=.032f;
        auto off=[&](float x,float y){ return p+Point{x*f*std::cos(a)-y*std::sin(a),x*f*std::sin(a)+y*std::cos(a)}; };
        for (int i : {-1,1}) {
            plate(Shoe,off(i*.053f,-.19f),.077f*f,.128f,a+.4f*q.swing*i,d+.004f);
            Point elbow=off(.025f*i,.087f);
            Point hand=active && i==1 ? q.wrist : off(.121f*i,.028f);
            Point l=hand-elbow;
            float angle=std::atan2(l.y,l.x);
            plate(Sleeve,elbow+l*.34f,l.len()*.84f,.115f,angle,d+.011f);
            plate(Wrist,elbow+l*.86f,l.len()*.54f,.084f,angle,d+.019f);
            if (i==1 && monk) plate(Broom,hand+Point{0,-.058f},.112f*f,.32f,-.21f*f,d+.022f);
            if (active && i==1) rod(hand,1,d+.022f);
            if (active && i==-1) rod(hand,0,d+.022f);
        }
        plate(monk?Habit:Robe,p,.298f*f,.34f,a,d+.014f);
        plate(monk?Shaven:Crown,off(0,.209f),.19f*f,.217f,a,d+.019f);
        rod(off(0,.12f),active?0:2,d+.02f);
    }
    void scene() {
        quad({-1.5f,1.8f,0},{1.5f,1.8f,0},{1.5f,0,0},{-1.5f,0,0},0,-2);
        if(h==Stolen || q.blink) return;
        for(int i=0;i<5;++i) {
            const Point r=roof(i);
            bool hot=false;
            for (int j=0;j<q.fires();++j) if (order[j]==i) hot=true;
            plate(i==2 || i==4 ? HouseFront : Cottage,{r.x,r.y*.5f},.53f,r.y,0,.021f);
            if (hot) {
                for(int j=-1;j<=1;++j) {
                    float sway=std::sin(t*8+i*9+j*3);
                    plate(Flame,{r.x+j*.11f,r.y*.66f},.253f,r.y*(j?.78f:1.15f)+.08f*sway,.15f*sway,.031f);
                }
                for(int j=0;j<6;++j) {
                    float rise=std::fmod(t*.58f+j*.19f,1.f);
                    plate(Flame,{r.x+.17f*std::sin(j+i+rise*5),r.y+.38f*rise},.014f,.04f*(1-rise),rise,.034f);
                }
            }
        }
        if(q.sealed) {
            for(int i=-3;i<=3;++i) plate(Rampart,{.42f*i,.58f},.427f,.47f,0,.026f);
            plate(Blade,{0,.67f},.13f,.29f,3.14f,.04f);
            plate(Seal,{0,.72f},.245f,.245f,0,.053f);
            person({-.53f,.89f},true,false);
            return;
        }
        if (q.act>=2 || !q.live) dragon();
        if(q.flash && q.act==2) {
            Point start=q.pos+Point{.18f*q.flip,-.04f};
            for(int j=0;j<6;++j) {
                float a=j/6.f;
                plate(Flame,start*(1-a)+q.impact*a,.085f,.12f,1.57f*q.flip,.107f);
            }
        }
        if(q.live && q.act<2) person(q.act==0?q.pos:Point{.89f,.88f},false,q.act==0);
        if(q.act==1) {
            Point point=q.pos+Point{.068f*q.flip,.1f}*q.reach;
            plate(Blade,point,.163f*q.flip,.36f,(-.42f-.7f*q.reach)*q.flip,q.gap+.069f);
        }
        if(q.act==1) rod(q.pos,0,q.gap);
        if(q.act>=3) person(q.pos,true,true);
        if (q.flash && q.act!=2) {
            for (int j=0;j<7;++j) {
                float a=j*.8976f;
                Point mote=q.impact+Point{std::sin(a),std::cos(a)}*(.22f-.01f*q.flash);
                plate(Seal,mote,.00145f*q.flash,.002f*q.flash,a,.065f);
            }
        }
        if(q.live && !q.ready) {
            float r=.12f+.018f*std::sin(6*t);
            bool last=q.act==4 && q.beat==3;
            if(last) r=.191f+.03f*std::sin(6*t);
            plate(last ? Heart : Seal,q.aim,r,r,last?0:t*.54f,q.act==4?q.gap+.054f:.039f);
        }
    }
    void draw(int mode,const Picture& pic,float seconds,bool rear) {
        n=0; h=mode; q=pic; t=seconds; back=rear;
        power=q.blink?0.f:h==Stolen?.18f:1.f;
        fittings(h,[&](Wood k,float a,float b,float c,float w,float y,float z){ furniture(k,a,b,c,w,y,z); });
        if(!built(h)) { opaque=n; return; }

        if(h==Stolen) {
            // A match underneath the vacant hook.
            V tip{-2.55f,.705f,.49f};
            line(tip-V{.09f,.082f,0},tip,.012f,bamboo);
            disc(tip,.023f,gilt);
            disc(tip+V{0,.015f,.003f},.012f+.004f*std::sin(t*23),lit);
        }
        if (!q.live && h!=Stolen) for(int i=0;i<=links;++i) q.body[i]={1.07f-.178f*i,1.13f+.21f*std::sin(t+float(i)*.76f)};
        if (beat>=0) violin();
        opaque=n;
        scene();
        if(back) {
            // Reflection of the audience face, above the back row.
            const int start=n;
            back=false; scene(); back=true;
            // A second silvered plate on the lid gives the same view around the edge of the silk.
            const int stop=n;
            for(int i=start;i<stop && n<capacity;++i) {
                Corner a=data[i];
                a.p={2.55f-.45f*a.p.x,.55f+.45f*a.p.y,.355f-a.p.z};
                data[n++]=a;
            }
            for (int i=start;i<stop;++i) {
                auto& v=data[i].p;
                v.x=3.65f-v.x; v.y+=floorY-deck-sill+1.98f; v.z=10.6f-screen-v.z;
            }
        }
        for(int i=-1;i<=1;++i) if (i || (h!=Stolen && (q.act<2 || q.sealed)))
            plate(i<0 ? Blade : i>0 ? Habit : Head,{-2.55f+i*.43f, .91f},.37f,.42f,.04f*std::sin(3*t+i),.36f,true);
    }
};
} }
