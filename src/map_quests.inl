// Included by map.cpp. Home only. One destination per Tab stop, including
// both possible hires and each outstanding interview in the town.
namespace guide {
using objectives::Page;
using objectives::Pin;
using objectives::Goal;
constexpr COLORREF gold = RGB(255,203,89), mint = RGB(99,225,204);
constexpr COLORREF paper = RGB(245,240,224), muted = RGB(181,194,203);
constexpr uint32_t ink = 0xff0b121a;
int focus = -1;
volatile LONG next = 0;

int width(int w, int h) {
    return std::min(w*2/5, std::max(171, h*46/100));
}

void rect(Layer& l, int x, int y, int w, int h, uint32_t colour) {
    int a = std::max(0,x), b = std::min(l.w,x+w);
    if (a >= b) return;
    for (int j=std::max(y,0); j<std::min(y+h,l.h); ++j)
        std::fill(l.pix+j*l.w+a, l.pix+j*l.w+b, colour);
}

// A dark keyline keeps the diamonds legible on both water and light floors.
void badge(Layer& l, int x, int y, int r, bool secondary, bool selected = false) {
    for (int dy=-r-2; dy<=r+2; ++dy) {
        const int line = y+dy;
        if (line<0 || line>=l.h) continue;
        for (int dx=-r-2; dx<=r+2; ++dx) {
            if (x+dx<0 || x+dx>=l.w) continue;
            const int d = std::abs(dx)+std::abs(dy);
            if (d>r+(selected?2:0)) continue;
            const bool cut = secondary ? d<=r/3 : std::abs(dx)<=r/10 &&
                             ((dy>=-2*r/5 && dy<=0) || std::abs(dy-r/3)<=r/11);
            l.pix[line*l.w+x+dx] = d>r ? 0xfffff5cf : d>=r-std::max(0,r/8-1) || cut ? ink :
                                   secondary ? 0xff61e9cd : 0xffffc64c;
        }
    }
}

const wchar_t* title(Goal goal, bool ko) {
    switch(goal) {
    case Goal::Bell: return ko ? L"\uc131 \ube0c\ub77c\uc774\ub4dc \uc885\ud0d1\uc758 \ub808\ubc84 \ub2f9\uae30\uae30" : L"The lever at St Bride\u2019s";
    case Goal::Gallery: return ko ? L"\uc5f4\ub9b0 \uc804\uc2dc\uc2e4 \ubcf4\uae30" : L"Look at the gallery";
    case Goal::Case: return ko ? L"\uc804\uc2dc\uc2e4\uc758 \ubc27\uc904 \ubc1c\uc0ac\uae30 \ucc59\uae30\uae30" : L"The lifeboat case";
    case Goal::Rest: return ko ? L"\uc11c\uc7ac\uc5d0\uc11c \uc7a0\uae50 \uc26c\uae30" : L"Rest in the study";
    case Goal::StudyExit: return ko ? L"\uc11c\uc7ac\uc5d0\uc11c \ub098\uac00\uae30" : L"Leave the study";
    case Goal::Phone: return ko ? L"\uc804\ud654 \ubc1b\uae30" : L"Answer the phone";
    case Goal::Town: return ko ? L"\uc678\ucd9c\ubcf5\uc73c\ub85c \uac08\uc544\uc785\uae30" : L"Change for town";
    case Goal::Car: return ko ? L"\ucc28 \ud0c0\uae30" : L"Take the car";
    case Goal::Inn: return ko ? L"\uce74\ud398\uc5d0\uc11c \ub098\ud2c0\ub77c \ucabd \uc0ac\ub78c \ub9cc\ub098\uae30" : L"Meet the contact";
    case Goal::Callum: case Goal::Geoffrey: return ko ? L"\uac19\uc774 \uac08 \uc0ac\ub78c \uad6c\ud558\uae30" : L"Hire one companion";
    case Goal::Key: return ko ? L"\uc218\uc601\uc7a5 \ubc14\ub2e5 \uc5f4\uc1e0 \ucc3e\uae30" : L"Find the pool key";
    case Goal::Outfit: return ko ? L"\uc637\uc7a5\uc5d0\uc11c \ud0d0\ud5d8\ubcf5 \uc785\uae30" : L"Get expedition kit";
    case Goal::Guns: return ko ? L"\ud574\ubcc0\uc5d0\uc11c \uad8c\ucd1d \ucc3e\uae30" : L"Find beach pistols";
    case Goal::Gate: return ko ? L"\uc708\uc2a4\ud134\uc5d0\uac8c \ub3cc\uc544\uac00\uae30" : L"Return to Winston";
    case Goal::Cave: return ko ? L"\uc124\uc0b0 \ub3d9\uad74\ub85c \ub4e4\uc5b4\uac00\uae30" : L"Enter the cave";
    case Goal::Wall: return ko ? L"\ub9cc\ub9ac\uc7a5\uc131\uc73c\ub85c \ucd9c\ubc1c\ud558\uae30" : L"Enter the Great Wall";
    case Goal::Greece: return ko ? L"\uadf8\ub9ac\uc2a4\ud589 \ubc30\ud45c \uc0ac\uae30" : L"A passage to Greece";
    case Goal::Egypt: return ko ? L"\uc774\uc9d1\ud2b8\ud589 \ubc30 \ud0c0\uae30" : L"A passage to Egypt";
    case Goal::Island: return ko ? L"\uc12c\uc73c\ub85c \uac00\ub294 \ubcf4\uae09\uc120 \ud0c0\uae30" : L"The supply boat";
    case Goal::Neighbour: return ko ? L"\uc21c\ubb34 \uc88c\ud310" : L"The turnip stall";
    case Goal::Auditions: return ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc624\ub514\uc158" : L"Auditions in Kingsmere";
    case Goal::Report: return ko ? L"\uc708\uc2a4\ud134\uc758 \uc624\ub514\uc158 \uc18c\uc2dd" : L"Winston\u2019s casting news";
    case Goal::Errand: return ko ? L"\uc9c0\uc5ed \uc758\ub8b0" : L"Local errand";
    case Goal::Site: return ko ? L"\uacf5\uc0ac \ud604\uc7a5 \ubc18\uc7a5 \ub9cc\ub098\uae30" : L"Meet the foreman";
    }
    return L"";
}

const wchar_t* where(const Pin& pin, bool ko) {
    switch(pin.goal) {
    case Goal::Bell: return ko ? L"\ub9c8\uc744 \uae38 \uc544\ub798 \uc131\ub2f9" : L"The church down the lane";
    case Goal::Gallery: case Goal::Case: return ko ? L"\uc11c\uc7ac \ub0a8\ucabd \uc804\uc2dc\uc2e4" : L"South of the library";
    case Goal::Rest: return ko ? L"\uc11c\uc7ac \ucc45\uc0c1" : L"The study\u2019s desk";
    case Goal::StudyExit: return ko ? L"2\uce35 \uc11c\uc7ac \ucd9c\uad6c" : L"Upstairs study door";
    case Goal::Phone: return ko ? L"\uce68\uc2e4 \ucc45\uc0c1 \uc704" : L"Bedroom desk";
    case Goal::Town: case Goal::Outfit: return ko ? L"\uc11c\uc7ac \ub3d9\ucabd \uc637\uc7a5" : L"East wardrobe";
    case Goal::Inn: return ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4 \ud0b9\uc2a4\uc6e8\uc774" : L"Kingsway, Kingsmere";
    case Goal::Key: return ko ? L"\uc800\ud0dd \uc218\uc601\uc7a5" : L"Manor pool";
    case Goal::Guns: return ko ? L"\ubd81\ub3d9\ucabd \uc808\ubcbd \uc544\ub798" : L"Below the NE cliff";
    case Goal::Gate: return ko ? L"\ud574\uc548 \ub108\uba38 \uc0b0\uae38 \uc785\uad6c" : L"Foot of the hill";
    case Goal::Cave: case Goal::Wall: return ko ? L"\ub208 \ub36e\uc778 \uc0b0\uae38 \uc704" : L"Up the snowy track";
    case Goal::Greece: return ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc5ec\uac1d\uc120 \ub9e4\ud45c\uc18c" : L"Night Star Ferries, Kingsmere";
    case Goal::Egypt: case Goal::Island: return ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc624\uc158 \ud0a4 \ubd80\ub450" : L"Ocean Quay, Kingsmere";
    default: return pin.name;
    }
}

// How many of the outstanding people are not in Kingsmere now: Page::absent, in a build whose Page has it.
template<class P> auto away(const P& p, int) -> decltype(p.absent) { return p.absent; }
template<class P> auto later(const P& p, int) -> decltype(p.comings) { return p.comings; }
template<class P> int later(const P&, long) { return 0; }
template<class P> auto coming(const P& p, int k, int) -> decltype(&p.coming[k][0]) { return p.coming[k]; }
template<class P> const wchar_t* coming(const P&, int, long) { return L""; }
template<class P> int away(const P&, long) { return 0; }

// Words over as many lines as they need; the height of them.
int wrapped(Layer& l, const std::wstring& s, HFONT f, int x, int y, int most, int line, COLORREF c) {
    int down = 0;
    for (size_t at=0; at<s.size();) {
        const int left = int(s.size()-at);
        int fit = 0;
        SIZE sz{};
        const HGDIOBJ was = SelectObject(l.tdc,f);
        GetTextExtentExPointW(l.tdc,s.c_str()+at,left,most,&fit,nullptr,&sz);
        SelectObject(l.tdc,was);
        size_t n = size_t(std::max(1,std::min(fit,left)));
        if (int(n)<left) if (const size_t gap = s.rfind(L' ',at+n); gap!=s.npos && gap>at) n = gap-at;
        text(l,s.substr(at,n).c_str(),f,x,y+down,0,c);
        down += line; at += n;
        while (at<s.size() && s[at]==L' ') ++at;
    }
    return down;
}

// head: where she is; without a town plan the level's name.
void panel(Layer& l, const Page& page, int sel, int w, const wchar_t* head) {
    const bool ko = page.ko;
    const int h = l.h, m = std::max(8,h/40), row = std::max(14,h*49/1000);
    const auto f = l.f_small;
    rect(l,0,0,w,h,0xfc101b24);
    rect(l,w-1,0,1,h,0xff394852);
    text(l,head,l.f_big,m,2*m,0,paper);
    int y = 3*m+row;
    auto section = [&](bool small) {
        rect(l,m,y-row*2/3,w-2*m,1,0xff344550);
        badge(l,m+row/3,y+row/5,row*2/5,small);
        text(l,small ? (ko?L"\uc11c\ube0c \ud018\uc2a4\ud2b8":L"SIDE QUESTS") : (ko?L"\uba54\uc778 \ud018\uc2a4\ud2b8":L"MAIN QUEST"),
             f,m+row,y+row/5,0,small?mint:gold);
        if(small && page.errands && w>=h*42/100) {
            wchar_t tally[32];
            swprintf_s(tally,ko?L"\uc9c0\uc5ed %d/%d":L"Local %d/%d",page.errands,page.favours);
            text(l,tally,f,w-m,y+row/5,2,mint);
        }
        y += row*3/2;
    };
    auto entry = [&](const wchar_t* s, bool selected, COLORREF colour) {
        if (selected) {
            rect(l,0,y-row/2,w-1,row,0xff233541);
            rect(l,0,y-row/2,3,row,colour==mint?0xff61e9cd:0xffffc64c);
        }
        text(l,s,f,m,y,0,selected?colour:paper);
        y += row;
    };
    section(false);
    int i = 0;
    if (page.count && !side(page.pins[0].goal)) {
        auto first = page.pins[0].goal;
        const bool hiring = first==Goal::Callum || first==Goal::Geoffrey;
        bool pair = page.count>1 && !side(page.pins[1].goal);
        if (hiring) entry(title(first,ko),false,gold);
        for (;i<page.count && !side(page.pins[i].goal); ++i) {
            const Pin& p = page.pins[i];
            const wchar_t* line = hiring ? p.name : title(p.goal,ko);
            if (pair || hiring) {
                wchar_t s[96];
                swprintf_s(s,L"%c   %ls",L'A'+i,line);
                entry(s,i==sel,gold);
            } else {
                entry(line,i==sel,gold);
                text(l,where(p,ko),f,m,y,0,muted);
                y += row;
            }
        }
    } else entry(ko?L"\ud604\uc7ac \ubaa9\ud45c \uc5c6\uc74c":L"No current objective",false,gold);
    y += row*2/3;
    section(true);
    const int gone = away(page,0);
    if (i==page.count && !page.needsGuns && !gone)
        text(l,ko?L"\uc9c4\ud589 \uc911\uc778 \ud018\uc2a4\ud2b8 \uc5c6\uc74c":L"No active side quests",f,m,y,0,muted);
    if (page.needsGuns) entry(ko?L"\uc8fc\ubbfc\uacfc \ub300\ud654 \u00b7 \uad8c\ucd1d \ud544\uc694":L"Villager \u00b7 bring pistols",false,mint);
    for (;i<page.count;) {
        const Goal g = page.pins[i].goal;
        int begin = i++;
        if (g!=Goal::Errand) while (i<page.count && page.pins[i].goal==g) ++i;
        wchar_t s[96];
        if (g==Goal::Auditions || g==Goal::Neighbour) {
            const bool cast = g==Goal::Auditions;
            swprintf_s(s,L"%ls   %d/%d",title(g,ko),cast?page.interviews:page.visits,cast?objectives::castCount:4);
        } else wcscpy_s(s,g==Goal::Errand ? page.pins[begin].name : title(g,ko));
        entry(s,sel>=begin && sel<i,mint);
    }
    // Who comes next, and when; the marks of these three lie on the map already.
    const int comings = later(page,0);
    for (int k=0;k<comings;++k) { text(l,coming(page,k,0),f,m+row/3,y,0,muted); y+=row*4/5; }
    if (gone>comings) {
        wchar_t s[64];
        swprintf_s(s,comings?(ko?L"\uadf8 \ubc16\uc5d0 %d\uba85\uc740 \uc9c0\uae08 \uc2dc\ub0b4\uc5d0 \uc5c6\uc74c":L"and %d more not in town now"):ko?L"\uc9c0\uae08 %d\uba85\uc740 \uc2dc\ub0b4\uc5d0 \uc5c6\uc74c":L"%d not in town now",gone-comings);
        text(l,s,f,m,y,0,muted);
    }
    if (page.seas) {                                                    // no errand and no mark on the map: only what she has been told
        y += row*3/2;
        for (int k=0;k<page.seas && y<h-row*4-m;++k) {
            const int size = wrapped(l,page.sea[k],f,m+(k?row/3:0),y,w-2*m-(k?row/3:0),row*4/5,k?muted:mint);
            y += size;
        }
    }
    if(boardAvailable)text(l,(keys::name(L"V", keys::PadR3)+(ko?L"   \ucf58\ud2f0 \ubcf4\uae30":L"   Storyboard")).c_str(),f,w-m,h-row*3-m+row/3,2,mint);
    rect(l,m,h-row*3-m-row/3,w-2*m,1,0xff344550);
    text(l,(keys::name(L"R", keys::PadBack)+(ko?L"   \uc800\uc7a5 / \ubd88\ub7ec\uc624\uae30":L"   Save / Load")).c_str(),f,m,h-row*3-m+row/3,0,gold);
    text(l,(keys::name(L"Tab", keys::PadRB)+(ko?L"   \ub2e4\uc74c \ubaa9\ud45c":L"   Next objective")).c_str(),f,m,h-row*2-m,0,muted);
    text(l,(keys::name(L"Space", keys::PadY)+(ko?L"   \ub0b4 \uc704\uce58":L"   Centre on Lara")).c_str(),f,m,h-row-m,0,muted);
}

// Keep the player's arrow readable at short range: a mark that would lie on it stands above it, on a thin leader from
// the true point. Both possible hires stand side by side, their letters outside. In pixels from the true point; it
// depends on the scale, not on what part of the map is seen, so the names can keep clear of it.
struct Shift { double x = 0, y = 0; int side = 0; };                   // side: where the letter goes, -1 left, 1 right
std::vector<Shift> settle(const Page& page, double lara_x, double lara_z, double ppu, int h) {
    const double r = std::max(9, h / 68), arrow = r + std::max(13., h * .023);
    std::vector<Shift> out(size_t(page.count));
    const auto px = [&](int i) { return (page.pins[i].x - lara_x) * ppu; };
    const auto py = [&](int i) { return (lara_z - page.pins[i].z) * ppu; };
    for (int i = 0; i < page.count; ++i)
        if (std::hypot(px(i), py(i)) < arrow) out[i].y = std::min(0., py(i)) - r * 3 - py(i);
    if (page.count > 1 && !side(page.pins[0].goal) && !side(page.pins[1].goal)) {
        out[0].side = out[1].side = 1;
        const double ax = px(0), ay = py(0) + out[0].y, bx = px(1), by = py(1) + out[1].y;
        if (std::abs(ax - bx) < r * 4.2 && std::abs(ay - by) < r * 2.4) {
            const int west = bx < ax - 1 ? 1 : 0, east = 1 - west;
            const double mid = (ax + bx) / 2;
            double y = std::min(ay, by);
            if (y > -arrow && y < arrow && std::abs(mid) < arrow + r * 1.4) y = -r * 3;
            out[west] = {mid - r * 1.4 - px(west), y - py(west), -1};
            out[east] = {mid + r * 1.4 - px(east), y - py(east), 1};
        }
    }
    return out;
}

// Distant main goals hug the map edge, beside whatever else lies there (keep). bar: rows at the bottom that are not map.
using Boxes = std::vector<trmap::plan::Names::Hole>;
struct Spot { int pin, x, y; bool edge; double dx, dy; };               // dx, dy: from the middle, for the arrow on the rim
std::vector<Spot> spots(const Page& page, int sel, const trmap::View& v, int w, int h, int left, int bar, const Boxes& keep) {
    std::vector<Spot> out;
    const int r=std::max(9,h/68), margin=r*2;
    const double my=(h-bar)*.5;
    const double mid=(w+left)*.5;
    const int maxX=(w-left)/2-margin, maxY=int(my)-margin;
    if (maxX<1 || maxY<1) return out;
    const auto shift=settle(page,v.lara_x,v.lara_z,v.ppu,h);
    int firstX=-1000, firstY=-1000;
    for (int j=page.count-1; j>=-1; --j) {
        if (j==sel) continue;
        const int i=j<0?sel:j;
        const Pin& pin=page.pins[i];
        const bool minor=side(pin.goal);
        double dx=(pin.x-v.cx)*v.ppu-left*.5, dy=h*.5+(v.cz-pin.z)*v.ppu-my;
        const double scale=std::max(std::abs(dx)/maxX,std::abs(dy)/maxY);
        if (scale>1 && minor && i!=sel) continue;
        bool edge=scale>1;
        if (edge) { dx/=scale; dy/=scale; }
        else {
            dx+=shift[i].x;
            const double low=-shift[i].y;
            dy+=dy+shift[i].y<-maxY && shift[i].y<0 ? low : shift[i].y;       // no room above: below her
        }
        int x=int(std::round(mid+dx)), y=int(std::round(my+dy));
        // From afar both hires lie in the same direction. Separate their
        // edge pins along the rim, retaining the actual bearing for each arrow.
        if (!minor && edge && std::abs(x-firstX)<5*r && std::abs(y-firstY)<3*r) {
            if (std::abs(dy)>=maxY-1) x=firstX+(firstX>left+8*r?-5:5)*r;
            else y=firstY+(firstY>h/2?-4:4)*r;
        }
        // A main goal under a box steps beside it as well, and points there.
        const int q=r*3/2;
        const auto taken=[&](int a, int b) {
            for (const auto& k : keep) if (a+q>k.x0 && a-q<k.x1 && b+q>k.y0 && b-q<k.y1) return true;
            return false;
        };
        if ((edge || !minor) && taken(x,y)) {
            int bx=x, by=y, way=1<<30;
            for (const auto& k : keep) for (const auto& to : {std::pair<int,int>{k.x0-q,y},{k.x1+q,y},{x,k.y0-q},{x,k.y1+q}}) {
                const int far_=std::abs(to.first-x)+std::abs(to.second-y);
                if (far_>=way || to.first<left+margin || to.first>w-margin || to.second<margin || to.second>h-bar-margin || taken(to.first,to.second)) continue;
                bx=to.first; by=to.second; way=far_;
            }
            if (way<1<<30) {
                if (!edge) { dx=x-bx; dy=y-by; edge=true; }
                x=bx; y=by;
            }
        }
        if (!minor && edge) { firstX=x; firstY=y; }
        out.push_back({i,x,y,edge,dx,dy});
    }
    return out;
}
std::vector<std::pair<int,int>> rim(const Page& page, int sel, const trmap::View& v, int w, int h, int left, int bar, const Boxes& keep) {
    std::vector<std::pair<int,int>> out;
    if (page.count) for (const auto& q : spots(page,sel,v,w,h,left,bar,keep)) if (q.edge) out.push_back({q.x,q.y});
    return out;
}

void pins(Layer& l, const Page& page, int sel, const trmap::View& v, int left, int bar, const Boxes& keep = {}) {
    const int r=std::max(9,l.h/68);
    const double mid=(l.w+left)*.5;
    const bool pair=page.count>1 && !side(page.pins[1].goal);
    const auto all=spots(page,sel,v,l.w,l.h,left,bar,keep);
    const auto shift=settle(page,v.lara_x,v.lara_z,v.ppu,l.h);
    for (const auto& q : all) {                                         // the leaders first: no line crosses a mark
        const auto& pin=page.pins[q.pin];
        const double tx=mid+(pin.x-v.cx)*v.ppu-left*.5, ty=l.h*.5+(v.cz-pin.z)*v.ppu;
        if (q.edge || (std::abs(tx-q.x)<2 && std::abs(ty-q.y)<2)) continue;
        const uint32_t c=side(pin.goal)?0x0f7f6a:0xb07a10;
        trmap::plan::line(l.pix,l.w,l.h,tx,ty,q.x,q.y,std::max(1.5,r*.12),c);
        trmap::plan::disc(l.pix,l.w,l.h,tx,ty,std::max(2.,r*.17),c);
    }
    for (const auto& q : all) {
        const int i=q.pin, x=q.x, y=q.y;
        const Pin& pin=page.pins[i];
        const bool minor=side(pin.goal), edge=q.edge;
        const double dx=q.dx, dy=q.dy;
        const int size=minor && i!=sel ? r*3/4 : r;
        if (edge) {
            const double k=r/std::max(1e-6,std::hypot(dx,dy));
            trmap::arrow(l.pix,l.w,l.h,x+dx*k,y+dy*k,std::atan2(dx,-dy),
                         r*.85,minor?.4f:1.f,minor?.94f:.78f,minor?.8f:.25f);
        }
        badge(l,x,y,size,minor,i==sel);
        if (pair && !minor) {
            wchar_t letter[]={wchar_t(L'A'+i),0};
            int to=edge || !shift[i].side ? (x>l.w-4*r?-1:1) : shift[i].side;
            for (const auto& k : keep) if (edge && x+to*3*r>k.x0 && x+to*r<k.x1 && y+r>k.y0 && y-r<k.y1) { to=-to; break; }
            // A dark disc under it: gold on cream says nothing.
            const int lx=x+to*(r*19/10);
            trmap::plan::disc(l.pix,l.w,l.h,lx,y,r*.72,0x0b121a,.86f);
            text(l,letter,l.f_small,lx,y,1,gold);
        }
        if (i==sel) {
            const auto s = where(pin,page.ko);
            SIZE sz{};
            SelectObject(l.tdc,l.f_small);
            GetTextExtentPoint32W(l.tdc,s,int(wcslen(s)),&sz);
            int tx=std::max(left+int(sz.cx)/2+8,std::min(l.w-int(sz.cx)/2-8,x));
            int ty=y+(y<5*r?1:-1)*(r+sz.cy/2+6);
            rect(l,tx-sz.cx/2-5,ty-sz.cy/2-3,sz.cx+10,sz.cy+6,ink);
            text(l,s,l.f_small,tx,ty,1,minor?mint:gold);
        }
    }
}

} // namespace guide
