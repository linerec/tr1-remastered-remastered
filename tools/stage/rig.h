// Lara at Home in a film, as src/film_live.inl has her there, without the game: her clips, her carriage, what holds and rests, her face.
// From the sweep of 2026-12-26 that went over every film with it. Used by lara.cpp alone.
#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <deque>
#include <set>
#include <array>
#include "../../src/film_game.h"
#include "../../src/film_face.h"
#include "../../src/film_braid.h"
#include "../../src/film_study.h"
#include "../../src/film_cast.h"
#include "../../src/home_props.h"
#include "../../src/house_doors.h"
#include "../../src/year_post.h"
#include "../../src/quest.h"
using namespace trmod;
namespace fs=std::filesystem;
using namespace std;
using street::V;
using street::Mat;
using posture::Joint;
using namespace filmmodel;
using filmcast::axes;
using filmcast::point;
using filmcontact::degrees;
using filmstudy::room;
using quest::StageCue;
using quest::Stroll;
using quest::stroll;
constexpr float rad=street::pi/180;
fs::path base,fit;
static Model lara;
filmgame::Moves bank;
size_t her_row=0;
vector<uint16_t> pictures;
inline V flip(V a){return {a.x,-a.y,a.z};}
inline Mat flip(Mat a){return {flip(a.x),flip(a.y)*-1,flip(a.z)};}
void init(){
    size_t row=0;
    if(!bank.load((base/"GYM.PDP").wstring())||!filmgame::skeleton(bank,0,lara,row))throw runtime_error("GYM skeleton");
    her_row=row;
    filmgame::move(bank,row,103,lara);
    if(!filmgame::borrow((fit/"models/clips_lara.fmd").wstring(),lara))throw runtime_error("clips");
    vector<uint8_t> raw;
    filmgame::whole((base/"GYM.MOT").wstring(),raw);
    size_t pos=12;
    for(unsigned i=0;i<filmgame::at<unsigned>(raw,8);i++){
        string name=(char*)&raw[pos];
        int rig=filmgame::at<unsigned short>(raw,pos+48),n=filmgame::at<unsigned short>(raw,pos+50),frames=filmgame::at<unsigned short>(raw,pos+52);
        pos+=60;
        if(!rig&&n==15){
            Clip c={};strcpy_s(c.name,name.substr(0,31).c_str());c.at=lara.rows.size();c.fps=30;c.frames=frames;c.loop=filmgame::at<unsigned>(raw,pos-4);
            lara.clip.push_back(c);
            for(int f=0;f<frames;++f){
                size_t a=pos+80*f;
                for(int k=0;k<=15;++k){
                    Row o;memcpy(&o,lara.bone[k].rest,sizeof o);
                    if(k==1)for(int j=0;j<3;++j)o.p[j]=filmgame::at<short>(raw,a+12+2*j)/(j==1?-434.f:434.f);
                    if(k){auto t=filmgame::decode(filmgame::at<unsigned>(raw,a+16+4*k));filmgame::quaternion(t,o.q);o.q[0]*=-1;o.q[2]*=-1;}
                    lara.rows.push_back(o);
                }
            }
        }
        pos+=frames*(20+4*n);
    }
    lara.ready(true);
}
struct Body {
    Joint j[15],raw[15],contact[15];
    filmstudy::Phone phone;
    films::Pose pos;
    acting::Pose face;
    V feet;
    float yaw;
};
set<string> missing;
void sample(Model& m,const films::Playing& play,float walked,vector<Row>& a,bool live=false,float ms=0){
    int now=play.now?m.find(play.now->clip):-1;
    if(play.now&&now<0)missing.insert(play.now->clip);
    const int idle=live?m.find("stage.poise"):m.clip.empty()?-1:0;
    m.pose(now<0?idle:now,now<0?ms*.001f:play.at,walked,a);
    int was=play.was?m.find(play.was->clip):idle;
    float u=play.was?play.much:live&&play.now&&play.now->at>0?films::clamp01((ms-play.now->at)/max(1.f,float(play.now->blend))):1.f;
    if(was>=0&&u<1){
        vector<Row> b;m.pose(was,play.was?play.before:ms*.001f,walked,b);
        for(size_t k=0;k<a.size();++k)a[k]=between(b[k],a[k],u);
    }
}
Body body(const films::Shot& s,float ms,bool after,filmcontact::Rest& rest,const films::Pose& put,const Stroll& walk,const string& wears){
    Body b{};
    auto& j=b.j;
    auto play=films::playing(s,"lara",ms);
    b.pos=put;
    b.feet={round(58368+b.pos.p[0]*434),round(2560-b.pos.p[1]*434),round(40960+b.pos.p[2]*434)};
    b.yaw=b.pos.yaw*rad;
    bool live=s.set.find("home")==0;
    vector<Row> a;
    if(walk.on&&!play.now&&lara.find(lara_walk::kNames[walk.now.clip])>=0){
        lara.pose(lara.find(lara_walk::kNames[walk.now.clip]),float(walk.now.frame)/30.f,0,a);
    }else sample(lara,play,b.pos.walked,a,live,ms);
    string take=play.now?play.now->clip:"";
    bool lie=take=="t_seat_aim",fit_=take.compare(0,4,"fit_")==0;
    b.face=filmface::face(s,"lara",ms,nullptr);
    if(after)filmface::waking(b.face,play);
    auto& l=b.face;
    for(auto& look:s.looks)if(look.who=="lara"&&ms>=look.at){
        V p{look.p[0],look.p[1],look.p[2]};
        if(!look.point){
            if(look.target=="ahead")continue;
            if(look.target=="lens"){auto c=films::camera(s,ms,[&](auto& who){return films::place(s,who,ms);});memcpy(&p,c.eye,12);}
            else{auto q=films::place(s,look.target,ms);if(!q.there)continue;memcpy(&p,q.p,12);p.y+=1.55f;}
        }
        V d=p-V{b.pos.p[0],b.pos.p[1]+1.59f,b.pos.p[2]};
        float u=posture::soft((ms-look.at)/700);
        l.turn=films::mix(l.turn,clamp(films::turn(b.pos.yaw,atan2(d.x,d.z)/rad),-74.f,74.f),u);
        l.nod=films::mix(l.nod,clamp(atan2(d.y,hypot(d.x,d.z))/rad,-30.f,30.f),u);
    }
    for(int k=0;k<15;++k){
        auto o=matrix(a[k+1]);Mat r=flip(axes(o));
        if(!fit_&&(k==7||k==14)){
            float h=k==7?-l.lean:l.lean+l.nod,t=k==7?l.shoulder+l.turn*.22f:l.turn*.78f-l.shoulder,z=k==7?-l.tilt*.31f:l.tilt;
            r=room(t*rad)*posture::spin({1,0,0},h*rad)*posture::spin({0,0,1},z*rad)*r;
        }
        int parent=lara.bone[k+1].parent-1;
        V p=flip(point(o))*434;
        if(live){
            r=street::decode(street::encode(r));
            if(k){auto off=lara.bone[k+1].rest;p=V{off[0],-off[1],off[2]}*434;}
            else p={round(p.x),round(p.y),round(p.z)};
        }
        j[k]=k?Joint{j[parent].p+j[parent].r*p,j[parent].r*r}:Joint{p,r};
    }
    copy(j,j+15,b.raw);
    if(lie){
        float gap=min({-52.f-j[0].p.y,-59.f-j[7].p.y,-55.f-(j[14].p+j[14].r*posture::kMiddle).y});
        for(auto& x:j)x.p.y+=round(clamp(gap+2.75f,-6.f,12.f));
        rest.settle(j,play.at,after?1.f:posture::soft((play.at-2.12f)/.54f)*(1-posture::soft((play.at-6.98f)/1.08f)));
        if(after)filmstudy::rest(j,1);
    }
    b.phone=filmstudy::phone(s,"lara",ms);
    if(after){
        if(take=="fit_reach"&&play.at<3)filmstudy::rest(j,1-posture::soft((play.at-1.75f)/1.25f));
        filmstudy::answer(j,b.phone,b.feet,b.yaw);
        if(lie||fit_||b.phone.weight>0){
            Mat prev=j[7].r;
            for(int k=8;k<=10;++k){
                Mat local=prev.inv()*j[k].r;prev=j[k].r;
                j[k].r=j[k-1].r*street::decode(street::encode(local));
                auto v=lara.bone[k+1].rest;j[k].p=j[k-1].p+j[k-1].r*V{v[0]*434,-v[1]*434,v[2]*434};
            }
        }
    }
    if(!lie&&!fit_&&(!after||b.phone.weight==0)){
        posture::Way w;w.body=(walk.on?.8f:1.f)*posture::open(j);       // kWalks (posture_play.h)
        w.stands=walk.on?0.f:!play.now?1.f:play.now->at>0&&!play.was?1-films::clamp01((ms-float(play.now->at))/max(1.f,float(play.now->blend))):0.f;
        posture::dress(w,posture::cloth(wears));w.skin=1;
        w.near_[0]=films::mix(posture::kTouches,posture::kHolds,films::held(s,"lara","right",ms));w.near_[1]=films::mix(posture::kTouches,posture::kHolds,films::held(s,"lara","left",ms));
        posture::lay(j,w);
    }
    filmcontact::clear(j);copy(j,j+15,b.contact);
    if(after)filmcontact::limits(j);
    return b;
}
