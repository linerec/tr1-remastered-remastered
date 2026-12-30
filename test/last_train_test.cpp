// last_train_test DIRECTORY (city.trc, minds.dat and citizens.dat), no game or disk persistence.
#include "../src/city_data.h"
#include "../src/city_mind_in.h"
#include "../src/city_last_train.h"
#include "../src/last_train_paint.h"
#include <chrono>
#include <cstdio>
#include <set>

using namespace trmod;
namespace lt = lasttrain;
static int errors;
#define CHECK(x) do { if (!(x)) { if (++errors<30) printf("FAIL %d: %s\n",__LINE__,#x); } } while (0)

static bool hears(unsigned c,int minute,minds::News& out) {
    minds::News v[12];
    for (int i=0,n=minds::heard(c,minute,v,12);i<n;++i) if (lt::ours(v[i].deed)) { out=v[i]; return true; }
    return false;
}
static void days(const citizens::Citizens& people,lt::Gift gift) {
    minds::forget();
    minds::in::boils=false;
    using Timer=std::chrono::steady_clock;
    double us=0;
    int steps=0, peak=0, before=0, after=0;
    unsigned versions[3]{};
    const auto pop=unsigned(people.citizens());
    std::set<unsigned> sample;
    for (int i=0;i<3;++i) {
        const auto c=lt::owner(i);
        CHECK(c<pop);
        if (c>=pop) return;
        printf("source %d #%u %ls %s\n",i,c,people.name(c,false).c_str(),people.ways(c));
        sample.insert(c);
    }
    CHECK(sample.size()==3);
    CHECK(!lt::book.key && lt::signalman()==lt::Silent && !lt::book.key);
    CHECK(!lt::give(gift,0));
    const int end=10*1440+1080;
    lt::progress({},1080);
    for (int day=0;day<20;++day) {
        const int base=day*1440;
        if (day==10) {
            lt::progress({31,32767,true,true},end);
            CHECK(lt::book.free() && lt::restored());
            CHECK(lt::give(gift,end) && !lt::give(lt::Museum,end));
            CHECK(lt::visiting(true) && !lt::visiting(false) && !lt::visiting(true));
            CHECK(!lt::tremble(base+1427,true));
            for (int i=0;i<15;++i) {
                CHECK(lt::return_one()==i);
                for (int j=0;j<3;++j) printf("%ls\n",lt::word(lt::U1_0+3*i+j,false));
            }
            CHECK(lt::return_one()<0 && lt::book.returned==32767);
        }
        if (day<10) {
            minds::News n{};
            CHECK(!hears(lt::owner(0),base+720,n));
            CHECK(!lt::tremble(base+1426,true) && !lt::tremble(base+1427,false));
            CHECK(lt::tremble(base+1427,true) && !lt::tremble(base+1427,true));
        }
        minds::Now now;
        for (int i=0;i<3600;++i) {
            now.minute=base+1080+i/10.;
            auto t=Timer::now();
            minds::in::news_step(now);
            const double u=std::chrono::duration<double,std::micro>(Timer::now()-t).count();
            us+=u; ++steps; peak=(std::max)(peak,int(u));
        }
        const int minute=base+1439;
        if (day==0) {
            for (int i=0;i<3;++i) {
                const auto c=lt::owner(i);
                const auto a=lt::exchange(c,~0u,minute,false,L"Midnight?");
                CHECK(a.first==6*i);
            }
            for (unsigned c=0;c<pop && sample.size()<20;++c) {
                minds::News n{};
                if (people.age(c)>=18 && hears(c,minute,n)) sample.insert(c);
            }
            for (unsigned c=0;c<pop && sample.size()<20;++c) if (people.age(c)>=18) sample.insert(c);
            bool exchanged=false;
            for (int k=0;k<20 && !exchanged;++k)
                exchanged=lt::exchange(lt::owner(0),lt::owner(1),minute-k*15,true,nullptr).reply>=0;
            CHECK(exchanged);
        }
        if (day==1) {
            if (gift==lt::Courier) lt::book.lady=1; else lt::book.paper=1;
            CHECK(lt::signalman()==lt::Key && lt::book.key && lt::signalman()==lt::ListenAgain);
        }
        if (day==4) {
            lt::progress({1,0,false,false},minute);
            CHECK(lt::signalman()==lt::Listen && lt::passing(lt::owner(0),minute)>=0);
        }
        if (day==8) lt::progress({15,0,true,false},minute);
        if (day>=10) {
            CHECK(lt::fresh(minute)==(day<17));
            CHECK(lt::printed(citizens::day_of_year(day))==(gift==lt::Courier && day<17));
        }
        int count=0;
        for (unsigned c=0;c<pop;++c) {
            minds::News n{};
            if (!hears(c,minute,n)) continue;
            ++count;
            CHECK(n.when<=minute && (day<17 ? n.twist<6 : n.twist>=6 && n.twist<9));
            const unsigned seed=n.deed-lt::firstStory;
            if (day<10 && seed<3) versions[seed]|=1u<<n.twist;
            else CHECK(day>=10 && seed==2u+gift);
        }
        printf("gift %d day %d know %d of %u, questions %d\n",int(gift),day-10,count,pop,lt::book.questions);
        if (!day) before=count;
        if (day==9) CHECK(count>before && count<int(pop));
        if (day==10) after=count;
        if (day==19) CHECK(count>after);
        for (unsigned c:sample) {
            minds::News n{};
            const bool aware=hears(c,minute,n);
            const auto a=lt::exchange(c,~0u,minute,false,L"23:47?");
            printf("  %u %ls  %s from %u hops %u  %ls\n",c,people.name(c,false).c_str(),aware?"heard":"unaware",n.from,n.hops,
                   a.first<0?L"(other news)":lt::word(a.first,false));
        }
        if (day==3 || day==12) {
            std::vector<uint8_t> kept;
            minds::save(kept);
            minds::forget();
            CHECK(minds::load(kept.data(),kept.size()) && lt::book.key);
            CHECK(day==3 ? !lt::restored() : lt::restored() && lt::book.gift==gift && lt::book.returned==32767);
            printf("saved %zu bytes\n",kept.size());
        }
    }
    for (auto mask:versions) CHECK(mask==63);
    CHECK(sample.size()==20);
    printf("versions %u %u %u, %d news steps avg %.3f us max %d us\n",versions[0],versions[1],versions[2],steps,us/steps,peak);
}
int main(int argc,char** argv) {
    std::set<std::wstring> en,ko,names;
    for (auto& w:lt::words) { CHECK(*w.en && *w.ko); CHECK(en.insert(w.en).second); CHECK(ko.insert(w.ko).second); }
    for (auto s:lt::names) CHECK(names.insert(s).second);
    if (argc<2) return errors!=0;
    std::string path=argv[1],why;
    std::wstring dir(path.begin(),path.end());
    citizens::Citizens people;
    traffic::Net net;
    city::File file;
    if (!people.load((dir+L"\\citizens.dat").c_str()) || !file.load((dir+L"\\city.trc").c_str(),why) || !net.bind(file,why)) {
        printf("data: %s\n",why.c_str()); return 1;
    }
    minds::World world;
    world.book=world.told=&people;
    world.net=&net;
    if (!minds::open(dir.c_str(),world)) return 1;
    for (auto gift:{lt::Courier,lt::MrsVale,lt::Museum}) days(people,gift);
    minds::close();
    printf("last_train_test: %d failed\n",errors);
    return errors!=0;
}
