// One directory for the live town and the room without a renderer.
// A traffic destination can be a yard, a table or a stretch of track.
#pragma once
#include "city_ground.h"
#include "city_net.h"
#include "city_data.h"
#include "city_rooms_data.h"
#include "city_citizens.h"
#include "almanac.h"
#include "year_air.h"
#include <cmath>
#include <cstring>
namespace trmod { namespace ground {
struct Directory {
    std::vector<int> sites[Chemist+1];
    void start(const citizens::Citizens& book,const traffic::Net& net,const city::File& cityFile){
        size_t nh;
        auto houses=cityFile.get<rooms::House>("ROOM",nh);
        for(auto& v:sites)v.clear();
        for(int i=0;i<book.places() && unsigned(i)<net.places.n;++i){
            const auto k=net.places[i].kind;
            const char* n=book.place_name(i);
            if(k==traffic::Phone)sites[Telephone].push_back(i);
            if(k==traffic::Post && std::strstr(n,"postbox"))sites[PostBox].push_back(i);
            if(k==traffic::Station && suitable(Station,n))sites[Station].push_back(i);
            if(k==traffic::Home)continue;
            if(suitable(Doctor,n))sites[Doctor].push_back(i);
            if(suitable(Chemist,n))sites[Chemist].push_back(i);
            if(suitable(PostOffice,n))sites[PostOffice].push_back(i);
            bool serves=suitable(Tea,n);
            for(size_t j=0;j<nh;++j)if(houses[j].place==i){
                const auto& r=houses[j];
                if(r.kind==rooms::Cafe || r.kind==rooms::Pub || !std::strncmp(r.name,"grand_hotel",16))serves=true;
                if(!std::strncmp(r.name,"post_office",16) && !suitable(PostOffice,n))sites[PostOffice].push_back(i);
                if(!std::strncmp(r.name,"booking_hall",16) && !suitable(Station,n))sites[Station].push_back(i);
            }
            if(serves && !std::strstr(n,"cafe table")){
                sites[Tea].push_back(i);
                sites[Dry].push_back(i);
            }
        }
    }
    int nearest(const traffic::Net& net,uint32_t need,float x,float z,int minute)const{
        if(need>Chemist)return -1;
        float best=1e30f;int at=-1;
        for(int i:sites[need]){
            const auto& p=net.places[i];
            if(need==Tea && p.kind==traffic::Pub && (minute<660 || minute>=1080))continue;
            const float dx=p.x-x,dz=p.z-z,d=dx*dx+dz*dz;
            if(d<best){best=d;at=i;}
        }
        return at;
    }
};
inline bool sky(const Here& h,const year::Air& a_,Claim& c){
    const bool ko=h.ko;
    const wchar_t* line=a_.snow>.1f?(ko?L"\ub208\uc774 \uc624\uc796\uc544\uc694.":L"Snowing, for a start."):
        a_.rain>.5f?(ko?L"\uc544\uc8fc \uc3df\uc544\uc9c0\ub124\uc694.":L"Coming down in sheets."):
        h.rain?(ko?L"\ube44\uac00 \uc624\uae34 \ud558\ub124\uc694.":L"Bit wet out."):
        a_.fog>.3f?(ko?L"\uc548\uac1c\uac00 \uaf08\uc5b4\uc694.":L"Bit foggy out."):
        a_.warm<8?(ko?L"\uc300\uc300\ud574\uc694.":L"Pretty chilly."):
        a_.wind>.55f?(ko?L"\ubc14\ub78c\uc774 \uc138\uc694.":L"Quite a wind."):
        a_.warm>=20?(ko?L"\uaf64 \ub530\ub73b\ud574\uc694.":L"Quite warm out."):
        a_.cloud>.75f?(ko?L"\uc794\ub729 \ud750\ub838\ub294\ub370 \ube44\ub294 \uc548 \uc640\uc694.":L"Grey, but dry."):
        a_.cloud<.25f?(ko?L"\uad6c\ub984\ub3c4 \ubcc4\ub85c \uc5c6\uc5b4\uc694.":L"Hardly a cloud."):
        a_.warm<13?(ko?L"\uc880 \uc11c\ub298\ud574\uc694.":L"On the cool side."):
        a_.wind<.2f?(ko?L"\ubc14\ub78c\ub3c4 \uac70\uc758 \uc548 \ubd88\uc5b4\uc694.":L"Hardly a breath of wind."):
        (ko?L"\uc801\uc5b4\ub3c4 \ube44\ub294 \uc548 \uc624\ub124\uc694.":L"Dry, at least.");
    wcscpy_s(c.words,line);c.source=Saw;
    if(h.leaving>=0 && (h.working || h.rain)){
        c.leads={Plan,0};c.next=When;
        wcscpy_s(c.ask,h.working?(ko?L"\uc5b8\uc81c \uc77c \ub05d\ub098\uc138\uc694?":L"When do you finish?"):(ko?L"\ube44 \uc624\ub294\ub370 \uc5b8\uc81c\ucbe4 \uac00\uc138\uc694?":L"When do you have to go out in it?"));
    }
    return true;
}
inline void calendar(Here& h,int day){
    const auto date=almanac::date(day);
    h.dayOfMonth=date.day;h.friday=date.weekday==4;h.sunday=date.weekday==6;h.holiday=year::holiday(day);
}
// HOUR is Sunday first, two possible intervals each day, ending by 04.00.
inline void board(Claim& c,const float* hours,int date,int minute){
    if(!hours)return;
    const auto day=year::holiday(date)?0:(almanac::date(date).weekday+1)%7;
    auto start=hours+4*day;
    if(minute<240)minute+=1440;
    bool always=true;
    for(int i=0;i<7;++i)if(hours[i*4]>4 || hours[i*4+1]<28)always=false;
    if(always)return;
    c.shut=true;c.closedDay=true;
    if(date!=358)for(int i=0;i<=2;i+=2){
        const int a=int(start[i]*60+.5f),b=int(start[i+1]*60+.5f);
        if(a>=b)continue;
        c.closedDay=false;
        if(minute<a){c.change=a;return;}
        if(minute<b){c.change=b;c.shut=false;c.soon=b-minute<=30;return;}
    }
    for(int offset=1;offset<=7;++offset){
        const int when=(date+offset)%365;
        if(when==358)continue;
        const int w=year::holiday(when)?0:(almanac::date(when).weekday+1)%7;
        for(int i=w*4;i<w*4+4;i+=2)if(hours[i]<hours[i+1]){
            c.change=int(hours[i]*60+.5f);c.opensInDays=offset;return;
        }
    }
}
} }
