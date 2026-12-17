// Westborough's clock is shared by walkers and the optional companion.
#pragma once
#include <cstdint>
namespace trmod { namespace town {
constexpr int minutes(int ticks){return 480+ticks/90;}
enum Duty { Round, Open, Collect, Deliver, Break, Meet, Tidy, Return, Night, Attend };
struct Slot { int duty,minute,until,pace,stay; };
inline Slot schedule(int ticks,int seed,int style){
    // Each row is a day for a different trade, starting at midnight.
    constexpr int starts[]={0,360,465,555,675,755,845,985,1100,1220,1350,1440};
    constexpr int rows[][11]={
        {Night,Round,Open,Round,Meet,Break,Round,Collect,Round,Meet,Night},
        {Night,Collect,Open,Deliver,Tidy,Break,Collect,Meet,Tidy,Return,Night},
        {Night,Open,Collect,Deliver,Round,Break,Deliver,Collect,Deliver,Return,Night},
        {Night,Collect,Open,Round,Deliver,Break,Meet,Collect,Tidy,Return,Night},
        {Night,Open,Meet,Round,Collect,Break,Round,Meet,Break,Return,Night},
        {Night,Return,Open,Deliver,Meet,Break,Collect,Deliver,Return,Meet,Night},
        {Night,Open,Attend,Round,Collect,Break,Attend,Meet,Return,Attend,Night}
    };
    const int offset=(seed*13)%37-18;
    const int m=minutes(ticks),local=m-offset;
    int index=0;
    while(index<10 && local%1440>=starts[index+1])++index;
    int row=0;
    while(row<6 && (1<<row)!=style)++row;
    int task=rows[row][index];
    if(index==2 && seed%3!=0){
        constexpr int early[]={Round,Collect,Deliver,Collect,Round,Meet,Attend};
        task=early[row];
    }
    if(task==Night && seed%4==0)task=Round;
    int speed=task==Deliver || task==Open?112:task==Break || task==Night?79:97;
    return {task,m,local/1440*1440+starts[index+1]+offset,speed,
            (task==Night?265:task==Break?176:task==Meet?114:task==Deliver?12:39)+seed%23};
}
// Two endpoints and two intermediate stops on a checked pedestrian pavement. Each journey
// starts at the previous stop. Never reverse in the middle of a crossing.
inline int stop(int duty,unsigned trip,int seed){
    constexpr int stops[][4]={{0,100,0,100},{0,72,0,100},{0,100,0,74},{0,100,28,100},
        {0,73,27,100},{0,72,0,100},{26,100,0,74},{0,100,0,100},{0,72,26,100},{0,100,26,100}};
    return stops[duty][(trip+(seed%2)*2)%4];
}
} }
