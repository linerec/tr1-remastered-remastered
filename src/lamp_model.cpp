// Station Square. A soldered reservoir, hinged chimney, drop catch and spring bail.
#define NOMINMAX
#include "lamp_model.h"
namespace trmod { namespace lamp_model {
using namespace kit;
namespace {
constexpr float tau=6.28318531f;
constexpr Paint burnished{0x655343,.32f,.84f}, japanned{0x302c29,.56f,.73f},
    brass{0xd4a25b,.29f,.96f}, rubbed{0x9d7950,.38f,.87f}, wire{0x433c35,.29f,.81f},
    dark{0x0e1013,.8f}, oak{0x633c29,.46f}, cloth{0x202631,.9f,0,CLOTH};
void stud(Mesh& m,V3 p,float size,int n){
    auto a=m.at;
    m.put(a*move(p)*rx(.25f*tau)).with(brass).lathe({{size,0},{size,.5f},{.7f*size,1},{0,1.1f}},n);
    if(n>6)m.put(a*move(p)*rz(p.x)).with(dark).box({-size*.65f,-.18f,1},{size*.65f,.18f,1.15f});
    m.put(a);
}
// Each pair is a graver position. Spaces lift the tool.
void inscription(Mesh& m,const char* word,float x,float y,float z,float size,Paint ink){
    auto letter=[](char c){
        switch(c){
        case 'R':return "00084857564404 2450 0020 4060";
        case 'e':return "03535445150401104051";
        case 's':return "55451504134251401001";
        case 'r':return "051510 13254554 0030";
        case 'v':return "052055 0525 4565";
        case 'd':return "484050 441504011040 2848";
        case '.':return "1011";
        case '1':return "072820 0040";
        case '9':return "1040515748180705144455";
        case '6':return "482817040110405153441403";
        case '2':return "06184857562401005051";
        case '3':return "06184857564424 445351401001";
        case '4':return "40480353";
        case '7':return "06085810";
        default:return "";
        }
    };
    auto width=[](char c){return c=='.'?4:c==' '?3:7;};
    for(auto p=word;*p;++p)x-=width(*p)*size*.5f;
    for(;*word;++word){
        const char* p=letter(*word);
        std::vector<V3> line;
        while(*p){
            if(*p==' '){m.with(ink).tube(line,.42f*size,5);line.clear();++p;continue;}
            line.push_back({x+(p[0]-'0')*size,y+(p[1]-'0')*size,z});p+=2;
        }
        m.with(ink).tube(line,.42f*size,5);
        x+=size*width(*word);
    }
}
void body(Mesh& m,int lod){
    int n=lod==0?56:lod==1?28:12, k=lod==0?9:5;
    m.with(japanned).lathe({{0,0},{44,0},{46,2},{45,5},{45,20},{46,22},{44,25},{0,25}},n);
    m.lathe({{0,99},{45,99},{46,102},{46,119},{45,122},{42,128},{37,133},{29,137},
             {27,139},{27,158},{0,158}},n);
    m.with(burnished).lathe({{0,158},{30,158},{29,160},{26,161},{24,164},{18,165},
                           {15,168},{10,169},{0,169}},n);
    if(lod<2){
        for(float h:{2.f,22.f,101.f,119.f,122.f})
            m.with(burnished).lathe({{44,h-1.6f},{46.3f,h-1.3f},{47,h},{46.5f,h+1},{44,h+1.5f}},n);
        for(float h:{138.f,149.f,158.f})
            m.with(burnished).lathe({{26,h-1},{28,h-.9f},{28.5f,h},{28,h+1},{26,h+1.2f}},n);
        for(int j=0;j<20;++j){
            m.put(ry(j*tau/20)).with(dark).plate(-1.62f,150,1.62f,157,26.7f,27.15f,1.6f,.22f,2);
        }
        m.put({}).with(rubbed).lathe({{20,24},{19,28},{14,31},{11,32},{10,37},{12,38},{12,40},
                                       {9,41},{9,46},{0,46}},n/2);
        for(int j=0;j<12;++j)m.put(ry(j*tau/12)).with(burnished).plate(-1.65f,43,1.65f,49,7,9,1.6f,.5f,2);
        m.put({}).with(dark).lathe({{4,44},{4,49},{0,49}},10);
        m.with(brass).plate(-10,123,10,129,39,45,3,1).plate(-9,107,9,112,44,47,2,.7f);
        for(float x:{-6.7f,6.7f}){stud(m,{x,126,45},1.3f,k);stud(m,{x,109,47},1.2f,k);}
        m.with(brass).plate(-3.8f,105,3.8f,125,45,48,1.6f,.7f);
        m.with(dark).plate(-1.8f,108,1.8f,114,48,48.3f,1.5f);
        stud(m,{0,110,48},1.5f,k);
        m.with(rubbed).tube({{-4,125,46},{4,125,46}},1.6f,k);
        m.put(move({0,106,47})*rx(-.73f)).with(brass).plate(-3.8f,-5,3.8f,1,0,1.3f,1.7f,.4f);
        m.put(ry(tau*.5f)).with(burnished).plate(-8,112,8,128,41,46,2,.7f);
        m.with(rubbed).tube({{-10,120,46},{10,120,46}},2,k);
        // A number stamped through the brown lacquer. The shoulders are still bright.
        m.put({}).with(rubbed).plate(-18,5,18,19,41,45.8f,2,.6f);
        stud(m,{-15,12,45.8f},1.1f,k);stud(m,{15,12,45.8f},1.1f,k);
        inscription(m,"23 47",.8f,8.4f,45.93f,.88f,{0x523e29,.56f,.7f,PRINT});
    }
    for(float side:{-1.f,1.f}){
        m.put(ry(side*tau*.25f)).with(wire).tube({{0,17,44},{0,25,47},{0,99,47},{0,107,44}},2.5f,k);
        m.with(burnished).plate(-5,126,5,143,33,37,4,1,2);
        stud(m,{0,138,37},3,k);
        if(lod<2){
            m.with(wire).tube({{-17,23,42},{-24,28,40},{-24,94,40},{-17,100,42}},1.1f,k);
            m.tube({{17,23,42},{24,28,40},{24,94,40},{17,100,42}},1.1f,k);
        }
    }
    if(lod<2)m.put({}).with(wire).lathe({{45,39},{46.4f,39.5f},{46.5f,40.4f},{45,41}},n);
    m.put({}).with(wire).tube({{-37,138,0},{-37,150,0},{-43,164,0},{-44,174,0},{-42,183,0},
        {-37,190,0},{-29,195,0},{-19,197,0},{19,197,0},{29,195,0},{37,190,0},{42,183,0},
        {44,174,0},{43,164,0},{37,150,0},{37,138,0}},2,k);
    if(!lod){
        std::vector<V3> coil;
        for(int i=0;i<=216;++i){
            float t=i/216.f,a=t*18*tau,r=2.9f+1.7f*std::sin(t*tau*.5f);
            coil.push_back({-21+42*t,ring+r*std::cos(a),r*std::sin(a)});
        }
        m.with(burnished).tube(coil,.98f,6);
    }else m.put(move({0,ring,0})*rz(-tau*.25f)).with(burnished).lathe({{2,-22},{5,-17},{5,17},{2,22}},8);
}
void cabinet(Mesh& m){
    m.with(oak).round({-155,270,0},{155,793,25},7).box({-148,425,20},{148,468,199});
    m.with(cloth).box({-139,468,25},{139,472,191}).box({-141,472,24},{141,762,29});
    for(float h:{420.f,757.f}){
        m.with(oak).round({-154,h,17},{154,h+22,204},4);
        m.with(rubbed).plate(-151,h+4,151,h+8,203,206,1,1);
    }
    for(float x:{-141.f,141.f}){
        m.with(oak).box({x-7,442,26},{x+7,757,40}).box({x-7,442,183},{x+7,757,200});
        m.with(rubbed).tube({{x,442,200},{x,757,200}},2);
        for(float y:{453.f,746.f})stud(m,{x,y,202},3,10);
    }
    m.with(oak).round({-126,332,20},{126,424,191},5);
    for(float y:{336.f,408.f})m.with(rubbed).plate(-118,y,118,y+2,190,193,1);
    m.with(brass).plate(-112,345,112,397,190,195,6,2);
    for(float x:{-99.f,99.f})stud(m,{x,371,195},4,10);
    inscription(m,"Reserved. 1962.",1,363,195.25f,1.94f,dark);
}
void figure(Mesh& m){
    for(float x:{-54.f,54.f}){
        m.put(move({x,0,0})).with(dark).lathe({{36,0},{33,144},{49,334}},9);
        m.round({-36,0,-37},{36,43,75},16);
    }
    m.put(scale(1,1,.66f)).with({0x13191f,.9f}).lathe({{134,163},{128,204},{104,393},{116,546},{138,582},{116,597},{63,616},{0,629}},20);
    m.lathe({{126,522},{133,530},{139,570},{64,617},{63,642},{46,644}},20);
    m.lathe({{105,389},{110,391},{110,409},{105,410}},20);
    for(float x:{-122.f,122.f})m.put(move({x,0,0})).with(dark).lathe({{18,263},{21,298},{32,301},{40,464},{33,567},{15,585}},10);
    m.put({}).with(dark).lathe({{38,599},{51,656},{53,704},{97,698},{98,705},{62,715},{54,766},{0,770}},16);
}
}
Mesh make(Part p,int lod){
    Mesh m;
    switch(p){
    case Iron: body(m,lod);break;
    case Fire:m.with({0xffffff,.5f,0,LAMP}).lathe({{1,47},{5,51},{6,55},{4,61},{2,66},{.3f,74}},12);break;
    case Flutes:{
        int n=lod==0?192:lod==1?48:16;
        for(int i=0;i<=n;++i){
            float a=i*tau/n,r=42+(lod?0:.48f*std::cos(48*a));
            V3 d{std::sin(a),0,std::cos(a)};
            auto q=m.vertex(d*r+V3{0,24,0},d);
            m.vertex(d*r+V3{0,100,0},d);
            if(i)m.face(q-2,q,q+1,q-1);
        }
        break;
    }
    case Case:cabinet(m);break;
    case Pane:
        m.sheet(-137,465,137,757,194);
        for(float x:{-142.f,142.f})m.quad({x,465,32},{x,465,193},{x,757,193},{x,757,32});
        break;
    case Stranger:figure(m);break;
    case Trace:m.box({-1,-1,-1},{1,1,1});break;
    case Sole:m.plate(-17,-50,17,-17,0,1,7).plate(-21,-8,21,53,0,1,19);break;
    default:break;
    }
    return m;
}
} }
