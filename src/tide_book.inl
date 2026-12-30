// Both copies use the same plates. The first spread opens at today's
// ribbon. On the twelve leaves red is low water and blue is high.
class TideBook final : public Book {
    static constexpr uint32_t blue=0xFF193953, red=0xFF963B2E, paper=0xFFF4EACF;
    int count() const override { return 13; }
    float hour_=0;
    Later freshPage_;
    bool selling_=false;
    Painter painter(int page) const override {
        return painted(1560,1060,[day=day_,hour=hour_,page,sale=selling_](paint::Canvas& c) {
            draw(c,day,hour,page,sale,false);
        });
    }
    static std::wstring date(int day,bool month=false) {
        const auto d=almanac::date(day);
        const wchar_t* names[]={L"January",L"February",L"March",L"April",L"May",L"June",
            L"July",L"August",L"September",L"October",L"November",L"December"};
        if (ko()) return std::to_wstring(d.month)+L"\uc6d4"+(month ? L"" : L" "+std::to_wstring(d.day)+L"\uc77c");
        return (month ? L"" : std::to_wstring(d.day)+L" ")+std::wstring(names[d.month-1]);
    }
    static void moon(paint::Canvas& c,int day,float x,float y,float r) {
        const double jd=almanac::julian(day,12);
        const float lit=float(almanac::moon_lit(jd)), side=almanac::moon_lit(jd+.25)>lit ? 1.f : -1.f;
        c.disc(x,y,r,r,blue);
        for (float a=1-r;a<r;a+=1) {
            const float b=side*sqrtf(r*r-a*a);
            c.line(x+b*(1-2*lit),y+a,x+b,y+a,paper,1.25f);
        }
        c.ring(x,y,r,blue,1.7f);
    }
    static void row(paint::Canvas& c,int day,float x,float y,bool month) {
        const tide::Page p(day);
        const float dx=(W-58)/(std::max)(4,p.count);
        if (month) c.text(std::to_wstring(almanac::date(day).day),L"Georgia",25,blue,x,y+9,44,paint::Canvas::RIGHT,true);
        else moon(c,day,x+24,y+35,20);
        for (int i=0;i<p.count;++i) {
            const auto q=p.row[i];
            const float a=x+58+i*dx;
            const uint32_t ink=q.high ? blue : red;
            wchar_t s[40];
            if (month) {
                swprintf_s(s,L"%02d.%02d  %.2f",q.minute/60,q.minute%60,q.metres);
                c.text(s,L"Georgia",p.count==5 ? 19.f : 23.f,ink,a,y+10,dx,paint::Canvas::CENTRE);
            } else {
                swprintf_s(s,L"%02d.%02d",q.minute/60,q.minute%60);
                c.text(s,L"Georgia",32,ink,a,y,dx,paint::Canvas::CENTRE,true);
                swprintf_s(s,L"%.2f m",q.metres);
                c.text(s,L"Georgia",26,ink,a,y+41,dx,paint::Canvas::CENTRE);
            }
            if (q.metres<.25f) c.oval(a+dx/2,y+(month ? 24 : 38),dx*.49f,month ? 21.f : 41.f,pen::PENCIL,2.8f);
        }
    }
    static void draw(paint::Canvas& c,int today,float hour,int page,bool sale,bool pocket) {
        using C=paint::Canvas;
        spread(c,0,blue,paper);
        auto title=[&](const std::wstring& s,float x,float y,float px) {
            c.text(s,pen::serif(),pen::size(px),blue,x,y,W,C::CENTRE,true);
        };
        auto key=[&](float x,float y) {
            c.text(ko() ? L"\ub9cc\uc870" : L"High water",pen::serif(),26,blue,x,y,240,C::CENTRE,true);
            c.text(ko() ? L"\uac04\uc870" : L"Low water",pen::serif(),26,red,x+240,y,220,C::CENTRE,true);
            c.text(ko() ? L"\uc2dc\uac01    m" : L"Time    m",pen::serif(),24,blue,x+468,y,180,C::CENTRE);
            c.line(x,y+40,x+W,y+40,blue,2);
        };
        if (page) {
            const int start=almanac::day_of(page,1);
            title(date(start,true)+L"   1997",L,56,40);
            title(ko() ? L"\ud0b9\uc2a4\ubbf8\uc5b4\ud56d   \xb7   \uc870\uc11d\ud45c" : L"Port of Kingsmere",R,56,40);
            key(L,116); key(R,116);
            for (int i=0;i<31 && almanac::date(start+i).month==page;++i) {
                const float x=i<16 ? L : R, y=160.f+47*(i%16);
                if (start+i==today) c.box(x,y,W,46,0x1F193953);
                row(c,start+i,x,y,true);
                c.line(x,y+46,x+W,y+46,0x40203953,1);
            }
            title(ko() ? L"\uc5f0\ud544 \ud45c\uc2dc   \xb7   \uc5f0\uc911 \uac00\uc7a5 \ub0ae\uc740 \uac04\uc870" : L"Pencil circles mark the year's lowest waters",R,888,23);
            title(book("tide.2"),L,926,21);
        } else {
            title(book("tide.title")+L"   1997",L,60,50);
            title(ko() ? L"\ud0b9\uc2a4\ubbf8\uc5b4\ud56d" : L"PORT OF KINGSMERE",L,127,29);
            c.line(L,183,L+W,183,blue,3);
            title(date(today),L,202,39);
            key(L,268);
            row(c,today,L,331,false);
            const float left=L+52, span=W-80;
            for (int i=0;i<=3;++i) {
                const float y=724.f-90*i;
                c.line(left,y,left+span,y,0x66193953,1.6f);
                c.text(std::to_wstring(i),L"Georgia",23,blue,L,y-16,36,C::RIGHT);
            }
            for (int i=0;i<=24;i+=6) {
                const float x=left+span*i/24;
                c.line(x,454,x,724,0x44193953,1.4f);
                c.text(std::to_wstring(i),L"Georgia",23,blue,x-28,729,56,C::CENTRE);
            }
            std::vector<float> xy;
            for (int i=0;i<=288;++i) {
                xy.push_back(left+span*i/288);
                xy.push_back(724-90*tide::printed(tide::level(today,i/12.)));
            }
            c.lines(xy,blue,4);
            const float x=left+span*hour/24, h=tide::printed(tide::level(today,hour));
            c.line(x,440,x,724,red,3);
            c.disc(x,724-90*h,7,7,red);
            wchar_t s[80];
            const int m=int(hour*60);
            swprintf_s(s,ko() ? L"\ud604\uc7ac  %02d:%02d     %.2f m" : L"Now   %02d.%02d     %.2f m",m/60,m%60,h);
            title(s,L,776,30);
            pen::Flow note{c,L,842,W};
            note.para(book("tide.1"),23,0,blue,C::CENTRE);
            title(ko() ? L"\uc55e\uc73c\ub85c \ub098\ud758" : L"The next four days",R,66,42);
            key(R,132);
            for (int i=1;i<5;++i) {
                const int day=(today+i)%365;
                const float y=182.f+140*(i-1);
                title(date(day),R,y,28);
                row(c,day,R,y+40,false);
                c.line(R,y+131,R+W,y+131,0x66193953,1.5f);
            }
            moon(c,today,R+71,826,51);
            int spring=today, neap=today;
            float big=-1,weakest=2;
            for (int i=0;i<16;++i) {
                const int day=(today+i)%365;
                const float force=tide::springs(day);
                if (force>big) { big=force; spring=day; }
                if (force<weakest) { weakest=force; neap=day; }
            }
            c.text((ko() ? L"\uc0ac\ub9ac    " : L"Springs    ")+date(spring),pen::serif(),30,blue,R+170,774,W-170);
            c.text((ko() ? L"\uc870\uae08    " : L"Neaps      ")+date(neap),pen::serif(),30,blue,R+170,827,W-170);
            title(book("tide.2"),R,903,22);
        }
        if (pocket) title(ko() ? L"\u2190 \u2192  \ub118\uae30\uae30      B / Esc  \ub2eb\uae30" : L"\u2190 \u2192   Turn leaf       B / Esc   Close",R,943,22);
        if (sale) title(ko() ? L"85\ud39c\uc2a4   \xb7   \uc55e\ub4a4\ub85c \uac78\uc73c\uba74 \ub36e\uc2b5\ub2c8\ub2e4" : L"85p     \xb7     Step away to put it back",R,943,22);
    }
public:
    using Book::Book;
    bool view(float*,float*) override { return false; }
    void begin(Play& p) override {
        freshPage_=Later{};
        hour_=p.hour; selling_=!account::tables;
        Book::begin(p);
    }
    const char* down() const override { return selling_ ? "bh_key_buy" : "book_shut"; }
    bool step(Play& p,bool pressed,uint32_t keys,uint32_t fresh,float dt) override {
        if (selling_ && pressed && sheet(now_) && !(fresh & (FWD|BACK)) && !far_from(p,at_,2)) {
            account::purchase("tables",ko());
            return false;
        }
        if (freshPage_.get()) {
            replace_sheet(0,std::move(freshPage_));
            freshPage_=Later{};
        }
        if (!now_ && !freshPage_.asked() && (day_!=p.day || int(hour_*60)!=int(p.hour*60))) {
            day_=p.day; hour_=p.hour;
            freshPage_.ask(painter(0));
        }
        return Book::step(p,pressed && !selling_,keys,fresh,dt);
    }
    static void read(uint32_t* pixels,int w,int h,int page) {
        paint::Canvas c(w,h);
        c.zoom(w/1560.f);
        draw(c,year::today(),year::hour(),page,false,true);
        auto* out=pixels;
        for (const uint32_t q:c.rgba()) {
            const uint32_t alpha=q>>24;
            *out++=(alpha<<24) | (((q&255)*alpha/255)<<16) | ((((q>>8)&255)*alpha/255)<<8) | (((q>>16)&255)*alpha/255);
        }
    }
};
struct BindBook { BindBook() { tide::paintBook=TideBook::read; } };
static BindBook bindBook;
