// The tower's lower gallery. Measurements are shared by both the level
// contacts and the offline walker. No original level pictures are used.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "dagger_door.h"
#include <atomic>
#include <cstring>
#if __has_include("museum.h")
#include "museum.h"
#endif

namespace trmod { namespace door {
using namespace kit;
Mat table(){
#if __has_include("museum.h")
    return museum::table();
#else
    return move({39.5f*1024,-1671,38.98f*1024})*scale(-1,-1,1);
#endif
}
namespace {
constexpr Paint iron{0x433930,.67f,.45f}, oak{0x986332,.8f}, straw{0xd3a45c,.9f};
constexpr Paint gold{0xd69a46,.35f,.68f}, line{0x271e1b}, pale{0xddd3bb};
constexpr Paint stone{0x807c79,.91f,0,WALLS}, fresh{0xbc7855,.83f,0,WALLS};
constexpr Paint lime{0xaca394,.77f,0,HAMMER}, glow{0xffdb88,.5f,0,LAMP};
void cord(Mesh& m,V3 a,V3 b,float r,Paint colour){
    m.with(colour).tube({a,b},r,8);
}
void shell(Mesh& m){
    for(int i=0;i<10;++i){
        const auto b=fabric[i];
        if(i==1 || i==3)continue;
        m.with(i==5?fresh:stone).box(b.a,b.b);
    }
    // Arched embrasures and a larger opening over the stone threshold.
    auto arch=[&](float z,float r,float sill,float spring){
        const float left=z-r,right=z+r;
        if(sill>0)m.with(stone).box({span,-20,left},{east,sill,right});
        const V3 mid{0,spring,z};
        for(int i=0;i<18;++i){
            auto arc=[&](int n,float dr){
                float a=n*10*kDeg;
                return mid+V3{0,std::sin(a),std::cos(a)}*(r+dr);
            };
            V3 a=arc(i,0),b=arc(i+1,0),c{0,1860,b.z},d{0,1860,a.z};
            V3 l{span,0,0},h{east,0,0};
            m.with(stone).quad(a+l,b+l,c+l,d+l).quad(a+h,d+h,c+h,b+h).quad(a+l,a+h,b+h,b+l);
            for(auto edge:{V3{span-4,0,0},V3{east+4,0,0}})
                m.with({i%2?0x998f81u:0x8b8377u}).quad(a+edge,b+edge,arc(i+1,65)+edge,arc(i,65)+edge);
        }
        m.with(lime).box({span-20,sill-28,left-26},{east+22,sill+9,right+26});
    };
    float z=0;
    for(float s:{1080.f,2160.f}){
        m.with(stone).box({span,-20,z},{east,1860,s-166});
        arch(s,166,459,781);
        z=s+166;
    }
    m.with(stone).box({span,-20,z},{east,1860,entry});
    arch((entry+exitPost)*.5f,(exitPost-entry)*.5f,0,978);
    // The springing course sits on a continuous projecting ledge.
    for(int side:{-1,1}){
        float x=side*(span-12.f);
        if(side<0)m.with(lime).box({x-18,908,0},{x+19,960,4096});
        else for(float s:{670.f,1620.f,2554.f,3900.f})
            m.with(lime).box({x-18,908,s-118},{x+19,960,s+118});
    }
    auto ring=[](int i,float depth,float z0){
        const float a=i*5*kDeg;
        return V3{(span-depth)*std::cos(a),960+(740-depth)*std::sin(a),z0};
    };
    for(int i=0;i<36;++i){
        auto bay=[&](float from,float to){
            m.with({0x887970,.9f,0,SHADE}).quad(ring(i,0,from),ring(i+1,0,from),ring(i+1,0,to),ring(i,0,to));
        };
        if(i>=7)bay(0,4096);
        else{
            // The high opening penetrates the vault. Continue its
            // soffit to the curve instead of slicing off the arch.
            bay(0,entry);bay(exitPost,4096);
            m.with(stone).quad(ring(i,0,entry),ring(i+1,0,entry),{span,ring(i+1,0,entry).y,entry},{span,ring(i,0,entry).y,entry});
            m.with(stone).quad(ring(i,0,exitPost),ring(i+1,0,exitPost),{span,ring(i+1,0,exitPost).y,exitPost},{span,ring(i,0,exitPost).y,exitPost});
            if(i==6){
                const float y=ring(7,0,0).y;
                m.with(stone).quad(ring(7,0,entry),ring(7,0,exitPost),{span,y,exitPost},{span,y,entry});
            }
        }
        for(float rib:{670.f,1620.f,2554.f,3695.f}){
            auto a=ring(i,32,rib-46),b=ring(i+1,32,rib-46);
            const V3 dz{0,0,92};
            m.with({i%2?0x837e77u:0x918b7fu}).quad(a,b,b+dz,a+dz)
                .quad(a,b,ring(i+1,0,rib-46),ring(i,0,rib-46))
                .quad(a+dz,b+dz,ring(i+1,0,rib+46),ring(i,0,rib+46));
        }
    }
    m.with(lime).box({-1048,1858,-26},{1050,1930,4120});
    for(int i=0;i<7;++i){
        float a=i*586.f;
        m.with(stone).box({816,1930,a},{1024,2190,a+356});
        m.with(pale).box({808,2190,a-8},{1032,2207,a+364});
    }
    // Flagstones and the open drain under the windows.
    m.with(lime).box({-800,0,28},{674,6,3762});
    m.with(line).box({674,0,28},{754,2,3762});
    m.with(lime).box({754,0,28},{800,6,3762});
    for(int k=0;k<74;++k)m.with(iron).box({674,2,40+k*50.f},{754,7,51+k*50.f});
    m.with(lime).box({640,4,entry},{1038,11,exitPost});
    // Outside and inside survey pins. Both ends of each course are physical.
    for(auto p:{V3{1024,0,outer},V3{1024,0,farPost},V3{-800,0,inner},V3{-800,0,stop}}){
        m.put(move(p)).with(gold).box({-7,0,-9},{7,550,9});
        m.with({0x993922}).round({-12,468,-43},{12,536,43},6);
        m.with(pale).box({-14,493,-42},{14,503,42});
    }
    m.put({});
    for(float s:{float(outer),float(farPost)})m.with(lime).box({1024,-1,s-17},{1510,6,s+17});
    // A cable under tension, each span hanging under its own weight.
    for(int k=0;k<4;++k){
        std::vector<V3> path;
        for(int i=0;i<=16;++i){
            float t=i/16.f;
            path.push_back({-195,1540-345*t*(1-t),580+780*(k+t)});
        }
        m.with(line).tube(path,6);
        if(k==3)break;
        m.put(move({-195,0,970+k*780.f}));
        cord(m,{0,1300,0},{0,1455,0},5,line);
        m.with(iron).lathe({{0,1286},{53,1286},{17,1325},{14,1350},{0,1350}});
        m.with(glow).lathe({{0,1230},{18,1236},{24,1256},{12,1286},{0,1294}});
        m.put({});
    }
    // Each strut runs to the underside of the plank.
    m.with(oak).round({bench.a.x,366,bench.a.z},bench.b,5);
    for(float s:{1740.f,2260.f}){
        for(float sign:{-1.f,1.f})cord(m,{662+sign*108,0,s},{662+sign*38,377,s},21,oak);
        cord(m,{577,110,s},{747,110,s},12,iron);
    }
    m.put(move({656,402,1850}));
    m.with({0x416c61,.35f,.2f}).lathe({{0,0},{29,0},{31,12},{31,115},{25,127},{0,127}});
    for(int h:{4,104,127})m.put(move({656,402.f+h,1850})).with(gold).lathe({{0,0},{32,0},{32,5},{0,5}});
    m.put(move({656,534,1850})).with(iron).lathe({{26,0},{26,28},{23,31},{0,32}});
    m.put(move({588,402,1917})).with(pale).lathe({{0,0},{20,0},{23,37},{19,37},{18,4},{0,4}});
    m.with({0x6a3720}).lathe({{0,31},{19,31}});
    m.put({});
    // A paper calendar. A single Saturday in the last column but one is ringed.
    m.with(pale).box({-795,444,1888},{-788,780,2170});
    m.with({0x9d332a}).box({-789,724,1888},{-785,780,2170});
    for(int i=0;i<31;++i){
        float y=684-(i/7)*46.f,w=1920+i%7*36.f;
        m.with(i%7==6?Paint{0xba4429}:iron).box({-788,y,w},{-784,y+14,w+12});
        if(i==19)m.put(move({-783,y+7,w+6})*rz(90*kDeg)).with({0xb12c20}).lathe({{15,0},{19,0}}).put({});
    }
}
} // namespace

Mesh build(Part part){
    Mesh m;
    switch(part){
    case Stone:
        shell(m);
        // Brass collar for a wooden spindle. The opening stays black.
        m.put(move({socketX,socketY,jamb+1})*rx(90*kDeg));
        m.with(gold).lathe({{40,0},{36,8},{17,8},{13,0}});
        m.with(line).lathe({{0,1},{16,1}});
        m.put({});
        // The weight hangs in front of the right reveal, partly hidden in an iron cage.
        for(float x:{694.f,785.f})cord(m,{x,0,620},{x,1200,620},7,iron);
        for(float y:{36.f,394.f,840.f,1180.f})cord(m,{694,y,622},{785,y,622},6,iron);
        break;
    case Panel:
        m.with(stone).box(leaf.a,leaf.b);
        for(int i=0;i<4;++i){
            float y=62+i*256.f;
            m.put(move({0,y,-23})).with(iron).lathe({{0,0},{21,0},{21,85},{0,85}});
            m.with(gold).lathe({{22,14},{22,22}});
        }
        break;
    case Broom:
        m.with(oak).lathe({{0,0},{10,0},{10,551},{0,551}},14);
        for(int i=0;i<17;++i){
            float x=i-8.f;
            cord(m,{x*2,535,0},{x*9,683-std::fabs(x)*1.4f,float(i%3-1)*13},10,
                i%3?straw:Paint{0x996737});
        }
        m.with(iron).lathe({{21,548},{30,576}});
        break;
    case Counter:
        m.put(move({739,0,586})).with(iron).lathe({{0,0},{33,0},{33,156},{27,180},{0,180}});
        m.with(gold).lathe({{34,58},{34,82}});
        cord(m,{0,180,0},{0,1390,0},6,oak);
        break;
    case Plate:case Point:case Down:
        m.with(part==Down?iron:part==Point?gold:lime).round({-74,-35,-30},{74,35,24},6,1);
        for(int i:{-1,1})cord(m,{-28,i*12.f,24},{28,i*12.f,24},3,part==Point?glow:part==Down?gold:iron);
        break;
    case Dust:
        for(int i=0;i<75;++i){
            const float x=float((i*719)%1490)-745,h=float(i*113%340),z=float(i*197%223);
            m.with(i%3?lime:pale).box({x,h,z},{x+4,h+6,z+4});
        }
        break;
    case Chalk:
        for(float slope:{-.43f,.43f})
            m.put(rz(slope)).with(pale).box({-6,-54,0},{6,54,3});
        break;
    case Meal:
        m.with(oak).box(lunch.a,lunch.b);
        m.put(move({-147,0,-39}));
        for(int i=0;i<4;++i)m.with(iron).box({312,44+i*72.f,390},{595,49+i*72.f,395});
        m.with({0x91412b}).round({317,314,132},{606,368,351},13);
        m.with(pale).box({321,362,157},{587,370,330});
        for(int i=0;i<13;++i){
            float x=336.f+(i*37)%209,z=299.f+(i*31)%25;
            m.with(straw).box({x,370,z},{x+3,373,z+4});
        }
        for(float a:{0.f,180.f}){
            m.put(move({304,370,198})*ry(a*kDeg));
            for(int i=0;i<5;++i){
                const float y=i*8.f;
                V3 l{-81,y,-66},r{64,y,-66},q{-81,y,59},h{0,8,0};
                m.with(i==1?Paint{0x699041}:i==2?Paint{0xd98166}:Paint{0xe7ba78})
                    .quad(l,r,r+h,l+h).quad(r,q,q+h,r+h).quad(q,l,l+h,q+h).quad(l+h,r+h,q+h,l+h);
            }
        }
        m.put(move({32,615,33})*rz(.14f)).with(pale).box({-130,-102,0},{130,102,3});
        m.with({0xffffff,1,0,PRINT}).quad({127,-100,4},{-127,-100,4},{-127,100,4},{127,100,4});
        m.with({0xb52f16}).box({-6,83,2},{6,95,10});
        break;
    case Glass:
#if !__has_include("museum.h")
        m.with(oak).box({-288,-96,-204},{288,-3,204});
        for(float x:{-260.f,260.f})for(float z:{-170.f,170.f})
            m.box({x-16,-391,z-16},{x+16,-96,z+16});
        m.with(glow).box({-260,-3,-174},{260,0,174});
#endif
        m.with({0xffffff,1,0,PRINT}).quad({-244,6,157},{244,6,157},{244,6,-157},{-244,6,-157});
        break;
    case Drawer:
        m.with(oak).box({-160,-75,197},{160,-71,326}).box({-160,-75,320},{160,-14,332});
        for(int i=0;i<46;++i){
            float h=-71+i*1.08f,d=(i%5)*2.f;
            m.with(i%2?pale:Paint{0xb7a78e}).box({d-151,h,218},{142+d,h+1,317-d});
        }
        for(float x:{-80.f,80.f})m.with(gold).tube({{x-24,-35,332},{x-15,-51,345},{x+15,-51,345},{x+24,-35,332}},3);
        break;
    default:break;
    }
    return m;
}

// Two dry rubbings, once into masks. Only the through-light composite
// changes. Work in square pixels on a 1024 by 660 bed.
namespace {
constexpr int high=660;
struct Rubbings {
    unsigned char ink[2][high][pixels]={};
    uint32_t out[pixels][pixels]={};
    uint32_t paperNote[400][512]={};
    Rubbings(){
        BITMAPINFO bi={};
        bi.bmiHeader={sizeof(BITMAPINFOHEADER),pixels,-high,1,32,BI_RGB};
        void* data=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        HBITMAP dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
        if(!dc || !dib || !data){if(dc)DeleteDC(dc);if(dib)DeleteObject(dib);return;}
        auto old=SelectObject(dc,dib);
        SetBkMode(dc,TRANSPARENT);
        auto brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
        auto pen=SelectObject(dc,GetStockObject(DC_PEN));
        auto text=[&](int x,int y,int pt,const wchar_t* label,bool red=false){
            auto f=CreateFontW(-pt,0,0,0,FW_BOLD,0,0,0,CHINESEBIG5_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"MingLiU");
            auto saved=SelectObject(dc,f);
            SetTextColor(dc,red?RGB(170,170,170):RGB(248,248,248));
            TextOutW(dc,x,y,label,int(wcslen(label)));
            SelectObject(dc,saved);
            DeleteObject(f);
        };
        auto stroke=[&](int x,int y,int xx,int yy,int w,int tone=232){
            auto h=CreatePen(PS_SOLID,w,RGB(tone,tone,tone));
            auto save=SelectObject(dc,h);
            MoveToEx(dc,x,y,nullptr);LineTo(dc,xx,yy);
            SelectObject(dc,save);DeleteObject(h);
        };
        auto numeral=[](int n){
            constexpr wchar_t digits[]=L"\u3007\u4e00\u4e8c\u4e09\u56db\u4e94\u516d\u4e03\u516b\u4e5d";
            std::wstring r;
            if(n>=20)r+=digits[n/10];
            if(n>=10)r+=L'\u5341';
            if(n%10)r+=digits[n%10];
            return r;
        };
        for(int k=0;k<2;++k){
            PatBlt(dc,0,0,pixels,high,BLACKNESS);
            SetDCPenColor(dc,RGB(114,114,114));
            if(!k){
                Rectangle(dc,35,33,989,627);Rectangle(dc,40,38,984,622);
                for(int i=0;i<47;++i){
                    auto n=numeral(i+1);
                    int x=i<24?64:875,y=50+(i%24)*24;
                    text(x,y,19,n.c_str(),i>=45);
                    if(i>=45)Rectangle(dc,x-7,y-1,x+76,y+23);
                }
                // A wall in plan with three embrasures, and its stairs.
                for(int i=0;i<2;++i){
                    int x=i?800:161;
                    for(int j=0;j<4;++j)Rectangle(dc,x,90+j*130,x+56,192+j*130);
                    for(int j=0;j<11;++j)stroke(x,118+j*44,x+56,118+j*44,2,84);
                }
                text(178,525,32,L"\u968e");
                text(797,525,32,L"\u9580");
                text(66,8,22,L"46");
                text(914,8,22,L"47");
            }
            // Opposite halves of the same three irregular registration
            // marks. A mirrored or quarter-turned triangle cannot close.
            for(auto a:{POINT{285,121},POINT{736,178},POINT{668,554}}){
                const int x=int(a.x),y=int(a.y);
                for(int i=0;i<18;++i){
                    float t=(i+18*k)*10*kDeg,u=t+10*kDeg;
                    stroke(x+int(24*std::cos(t)),y+int(24*std::sin(t)),x+int(24*std::cos(u)),y+int(24*std::sin(u)),7);
                }
                stroke(x,y,x+(k?39:-39),y,5);
            }
            // Two halves of the gate elevation, courses below, voussoirs above.
            for(int i=0;i<12;++i){
                int y=189+26*i;
                stroke(252,y,772,y,2,67);
                for(int j=0;j<6;++j){
                    int x=263+85*j+(i%2)*39;
                    if((j+i)%2==k)stroke(x,y,x,y+26,2,76);
                }
            }
            const int x=k?626:398;
            stroke(x,233,x,478,10);
            stroke(x,478,512,478,10);
            for(int j=0;j<18;++j){
                const float t=(18*k+j)*5*kDeg,u=t+5*kDeg;
                stroke(512+int(114*std::cos(t)),233-int(114*std::sin(t)),
                       512+int(114*std::cos(u)),233-int(114*std::sin(u)),10);
            }
            // An impression gives the socket. Its mate gives a sweeper's brush.
            if(k){
                text(413,155,49,L"\u6383");
                stroke(310,244,480,244,12);
                for(int j=-4;j<=4;++j)stroke(480,244+j*3,552,244+j*10,7);
                stroke(496,223,496,265,9);
            }else{
                for(int i=0;i<6;++i)Ellipse(dc,288+i,222+i,332-i,266-i);
                text(493,505,47,L"\u9580");
            }
            for(int i=0;i<7;++i){
                int a=512+(i-3)*76,b=324+std::abs(i-3)*32;
                int rank=0;
                while(sweep[rank]!=i)++rank;
                if(k){
                    stroke(a-34,b+29,a+34,b+29,6);
                    stroke(a+34,b-29,a+34,b+29,6);
                    text(a-18,b-19,36,numeral(rank+1).c_str());
                }else{
                    stroke(a-34,b-29,a+34,b-29,6);
                    stroke(a-34,b-29,a-34,b+29,6);
                }
            }
            GdiFlush();
            for(int y=0;y<high;++y)for(int i=0;i<pixels;++i)
                ink[k][y][i]=uint8_t(static_cast<uint32_t*>(data)[y*pixels+i]);
        }
        PatBlt(dc,0,0,512,400,BLACKNESS);
        auto script=CreateFontW(-59,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Ink Free");
        auto before=SelectObject(dc,script);
        SetTextColor(dc,RGB(255,255,255));
        TextOutW(dc,32,38,L"Two paces,",10);
        TextOutW(dc,116,105,L"as drawn.",9);
        TextOutW(dc,27,184,L"Sandwiches to",13);
        TextOutW(dc,40,248,L"show I got here",15);
        TextOutW(dc,286,310,L"first.",6);
        stroke(281,375,437,367,4);
        GdiFlush();
        for(int y=0;y<400;++y)for(int x=0;x<512;++x){
            const int paper=uint8_t(static_cast<uint32_t*>(data)[y*pixels+x]);
            const int inkValue=230-paper*2/3;
            paperNote[y][x]=0xff000000u|uint32_t(inkValue|((inkValue-17)<<8)|((inkValue-55)<<16));
        }
        SelectObject(dc,before);
        DeleteObject(script);
        SelectObject(dc,pen);SelectObject(dc,brush);SelectObject(dc,old);
        DeleteObject(dib);DeleteDC(dc);
    }
};
}
static Rubbings& sheets(){static Rubbings data;return data;}
const uint32_t* pencil(){return &sheets().paperNote[0][0];}
const uint32_t* image(Sheet s,bool together,bool solved){
    auto& paper=sheets();
    unsigned rng=716;
    for(int j=0;j<pixels;++j){
        const int y=j*high/pixels;
        for(int x=0;x<pixels;++x){
            int u=x-512-s.dx*29,v=y-330-s.dz*29;
            for(int k=0;k<s.turn;++k){int t=u;u=v;v=-t;}
            if(s.reverse)u=-u;
            int edge=296-(std::max)(std::abs(u),std::abs(v));
            const bool top=together && edge>=0;
            int a=paper.ink[0][y][x],b=top?paper.ink[1][330+v][512+u]:0;
            rng=rng*1664525+1013904223;
            int fibre=int(rng>>27)-16;
            int ink=top?(s.lamp?(std::max)(a,b):(std::max)(a/9,b)):a;
            if(top && edge<3)ink=150;
            const float k=(1.f-ink*.00355f)*(1.f+fibre*.0027f);
            float value=(s.lamp?249.f:top?194.f:160.f)*k;
            int r=int(value),g=int(.9f*value),bl=int(.68f*value);
            if(solved && b>147 && y>290 && y<455 && x>236 && x<790){r=144;g=34;bl=15;}
            paper.out[j][x]=0xff000000u|uint32_t((std::min)(255,r)|(g<<8)|(bl<<16));
        }
    }
    return &paper.out[0][0];
}

// One audio thread. Each impact has a fast contact noise followed by
// damped modes. A hollow brick has an air resonance and a second arrival.
namespace {
std::atomic<unsigned> pending{0};
struct Voice {
    int sample=0;
    float lo=0,slow=0;
    unsigned rng=1737;
    float noise(){
        rng=rng*1664525+1013904223;
        float n=float(rng>>8)/8388608.f-1;
        lo+=.19f*(n-lo);
        slow+=.031f*(lo-slow);
        return n;
    }
    float next(int type){
        const float t=sample++/44100.f,n=noise();
        auto ring=[](float x,float hz,float loss){
            return x<0?0.f:std::sin(x*6.2831853f*hz)*std::exp(-loss*x);
        };
        const float snap=(n-lo)*std::exp(-t*134);
        switch(type){
        case Dead:return 6200*(snap*.55f+ring(t,604,76)+.5f*ring(t,890,82));
        case Hollow:return 6300*(.35f*snap+ring(t,164,16)+.34f*ring(t,316,19)+.47f*ring(t-.056f,164,21));
        case Click:return 5700*(.7f*snap+ring(t,404,69)+.73f*ring(t-.044f,274,61));
        case Latch:return 4900*(ring(t,1080,32)+ring(t-.055f,1620,18)+ring(t-.082f,199,22));
        case Slide:case ChalkSound:
            return 3300*(type==Slide?lo:n-lo)*std::sin(t*43)*std::exp(-t*10);
        default:{
            float u=type==Fall?t*2.4f:t;
            float w=clamp(u*9,0,1)*clamp((1.45f-u)*7,0,1);
            return w*(slow*16200+lo*1800+1200*std::sin(380*u+lo)+
                1200*std::sin(575*u+std::sin(u*51)))+4400*ring(u-1.34f,94,16);
        }
        }
    }
};
}
void strike(Sound what){pending.fetch_or(1u<<what);}
void mix(int16_t* stereo,int frames){
    static Voice v[Last];
    static unsigned playing=0;
    const unsigned add=pending.exchange(0);
    playing|=add;
    if(!playing)return;
    for(int i=0;i<Last;++i)if(playing&(1u<<i)){
        if(add&(1u<<i))v[i]=Voice{};
        const int length=i==Grind?76000:i==Fall?33200:20200;
        for(int j=0;j<frames;++j){
            if(v[i].sample>=length){playing&=~(1u<<i);break;}
            const float a=v[i].next(i);
            for(int k:{2*j,2*j+1})stereo[k]=int16_t(clamp(stereo[k]+a,-32767,32767));
        }
    }
}
} } // trmod::door
