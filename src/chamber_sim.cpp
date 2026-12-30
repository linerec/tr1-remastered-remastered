#include "chamber_sim.h"
#include <algorithm>
#include <cmath>

namespace trmod::chamber {
float Run::goal() const {
    return phase==Ease ? back : stop==0 ? 18.f : stop==1 ? 9.f : 0.f;
}
void Run::enter(Phase p) {
    phase=p;
    age=fast=settled=taps=gap=slow=0;
}
Sound Run::step(Input k) {
    if (phase==Out) return Quiet;
    const bool tap=k.action && !pressed;
    const int turn=k.side==lastSide ? 0 : k.side;
    lastSide=k.side;
    pressed=k.action;
    if (ticks<90000000) ++ticks;
    if (age<90000000) ++age;
    if (palm) --palm;
    if (knock) --knock;
    if (ears) --ears;
    const bool driving=phase==Travel || phase==Ease;
    auto wheel=[&](float value,float target) {
        target=driving ? std::clamp(target,0.f,1.f) : 0.f;
        return value+std::clamp(target-value,-.115f,.043f);
    };
    air=wheel(air,k.supply);
    drain=wheel(drain,k.vent);
    float flow=.72f*air-.38f*drain*(.96f+.006f*depth);
    if (ears && flow>0) flow*=.28f;
    rate+=.22f*(flow-rate);
    depth=std::clamp(depth+rate/30,0.f,20.f);
    if ((depth<=0 && rate<0) || (depth>=20 && rate>0)) rate=0;
    spring+=.052f*(depth-needle)-.32f*spring;
    needle=std::clamp(needle+spring,0.f,21.f);
    if (phase==Signal) {
        // Play all the pulls first. A quiet space ends the player's group.
        const int end=12*(count()-1)+6;
        if (age<=end) {
            if ((age-1)%12==0) { knock=8; return Inside; }
            return Quiet;
        }
        if (tap) {
            taps=(std::min)(taps+1,5);
            gap=32; palm=8;
            return Outside;
        }
        if (gap && !--gap) {
            if (taps==count()) enter(Travel);
            else { enter(Signal); ++faults; return Repeat; }
        } else if (!gap && age>end+180) age=0;
        return Quiet;
    }
    if (phase==Ask) {
        choice=(choice+turn+3)%3;
        if (tap) {
            enter(Reply);
            speaking=0;
            left=52;
            return Question;
        }
        return Quiet;
    }
    if (phase==Reply) {
        if (--left>0 && !tap) return Quiet;
        if (!speaking) { speaking=1; left=112; return Answer; }
        said|=1<<choice;
        if (choice!=lead()) {
            choice=lead();
            enter(Ask);
            return Quiet;
        }
        if (stop==2) { enter(Out); return Bell; }
        said=choice=0;
        if (++detail==1) { enter(Ask); return Quiet; }
        ++stop;
        enter(Signal);
        return Quiet;
    }
    if (phase==Travel && !ears && (rate>.54f || rate<-.283f)) {
        if (++fast>=22) {
            ++faults;
            fast=0;
            if (rate>0) { knock=ears=64; return Bang; }
            back=(std::min)(20.f,std::ceil(depth+1.f));
            mist=1;
            enter(Ease);
            return Fog;
        }
    } else fast=0;
    const bool close=phase==Ease ? depth>=back-.24f :
                     stop==2 ? depth<=.015f : std::fabs(depth-goal())<.32f;
    if (!dummy && !close && std::fabs(rate)<.08f) {
        if (slow<480 && ++slow==300) { ++faults; return Drowsy; }
    } else slow=0;
    if (!close || std::fabs(rate)>.044f || air+drain>.1f) {
        settled=0;
        if (phase==Ease) mist=1;
        return Quiet;
    }
    ++settled;
    if (phase==Ease) {
        mist=(std::max)(0.f,1-settled/90.f);
        if (settled==90) enter(Travel);
    } else if (settled==27) {
        depth=goal(); rate=0;
        if (!dummy) enter(Ask);
        else if (stop==2) { enter(Out); return Bell; }
        else { ++stop; enter(Signal); }
    }
    return Quiet;
}
bool Run::valid() const {
    return phase>=Signal && phase<=Out && stop>=0 && stop<=2 && ticks>=0 && ticks<=90000000 &&
        age>=0 && age<=90000000 && detail>=0 && detail<=3 && slow>=0 && slow<=480 &&
        depth>=0 && depth<=20 && needle>=0 && needle<=21 &&
        std::fabs(spring)<1 && std::fabs(rate)<=1 && air>=0 && air<=1 && drain>=0 && drain<=1 &&
        mist>=0 && mist<=1 && back>=0 && back<=20 && fast>=0 && fast<22 && ears>=0 && ears<=64 &&
        faults>=0 && faults<=ticks && settled>=0 && settled<90 && taps>=0 && taps<=5 && gap>=0 && gap<=32 &&
        knock>=0 && knock<=64 && palm>=0 && palm<=8 && choice>=0 && choice<=2 &&
        lastSide>=-1 && lastSide<=1 && unsigned(pressed)<=1 && unsigned(said)<8 &&
        unsigned(speaking)<=1 && unsigned(dummy)<=1 && (phase!=Reply || (left>0 && left<=18000));
}
}
