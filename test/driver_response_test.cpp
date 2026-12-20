#include "../src/driver_response.h"
#include <cstdio>
using namespace trmod;
int main() {
    using namespace owner;
    int failed=0;
    auto check=[&](bool ok,const char* name){if(!ok){++failed;std::printf("FAIL %s\\n",name);}};
    check(decide({12,90,55})==Intent::Escape,"frightened driver");
    check(decide({75,22,20})==Intent::Protest,"calm driver");
    check(decide({62,58,96})==Intent::Return,"assertive driver");
    street::Frame invalid{};
    check(driver(invalid,{},{},{},sample(.4f),1)<0 && rider(invalid,{},sample(.4f))<0,"missing joints");
    int types[3]{};
    for(int i=241;i<=248;++i)++types[int(decide(crowd::profile(i)))];
    check(types[0] && types[1] && types[2],"roster variety");
    crowd::Reaction seen{};
    check(seen.see(crowd::Takeover,{35,10,50},244,7,0,0,true) &&
          seen.response==crowd::Scatter,"escape without combat");
    crowd::Reaction calm{};
    check(calm.see(crowd::Takeover,{80,13,40},241,7,0,0,true) &&
          calm.response==crowd::Object,"confident driver protests");
    check(opportunity(true,false,66,0,0,0)==Window::Waiting,"boarding");
    check(opportunity(false,true,63,0,0,0)==Window::Waiting,"player control");
    check(opportunity(false,true,64,0,0,0)==Window::Open,"stationary");
    check(opportunity(false,true,18,-3,0,0)==Window::Gone,"reverse");
    check(opportunity(false,true,18,0,2,2)==Window::Gone,"sideways slide");
    check(opportunity(false,false,18,0,0,0)==Window::Gone,"voluntary exit");
    Attempt grace{};
    bool waited=true;
    for(int tick=1;tick<75;++tick)
        waited &= grace.advance(opportunity(false,true,tick,0,0,0),true,false) && !grace.latch();
    check(waited && grace.advance(opportunity(false,true,75,0,0,0),true,false) && grace.latch(),
          "driver cannot pull until 2.5 seconds of player control");
    check(opportunity(false,true,61,8,8,0)==Window::Gone,"leaving during grace ends the attempt");
    Attempt a{};
    for(int n=0;n<60;++n)check(a.advance(Window::Waiting,true,false) && !a.latch(),"wait for control");
    for(int n=0;n<11;++n)check(a.advance(Window::Open,true,false) && !a.latch(),"offer getaway");
    check(a.advance(Window::Open,false,false) && !a.latch(),"lost reach");
    for(int n=0;n<12;++n)check(a.advance(Window::Open,true,false),"approach");
    check(a.latch() && !a.advance(Window::Gone,true,false),"departed car");
    a={};
    for(int n=0;n<12;++n)a.advance(Window::Open,false,true);
    check(!a.advance(Window::Open,false,true),"blocked route");
    a.age=210;
    check(!a.advance(Window::Waiting,false,false),"timeout");
    for(int j=0;j<=100;++j){
        auto f=sample(j*.01f);
        check(f.hold>=0 && f.hold<=1 && f.open>=f.hold && f.strain>=0 && f.strain<=1,"contact inside open door");
    }
    check(!sample(0).hold && sample(.4f).hold==1 && !sample(1).hold,"pull and release");
    std::puts(failed?"FAILED":"ALL PASS");
    return failed!=0;
}
