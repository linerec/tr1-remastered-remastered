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
    case Goal::StudyExit: return ko ? L"\uc11c\uc7ac\uc5d0\uc11c \ub098\uac00\uae30" : L"Leave the study";
    case Goal::Phone: return ko ? L"\uc804\ud654 \ubc1b\uae30" : L"Answer the phone";
    case Goal::Town: return ko ? L"\uc678\ucd9c\ubcf5\uc73c\ub85c \uac08\uc544\uc785\uae30" : L"Change for town";
    case Goal::Inn: return ko ? L"\uc5ec\uad00\uc5d0\uc11c \uc5f0\ub77d\ucc45 \ub9cc\ub098\uae30" : L"Meet the contact";
    case Goal::Callum: case Goal::Geoffrey: return ko ? L"\ub3d9\ud589\uc778 \ud55c \uba85 \uace0\uc6a9\ud558\uae30" : L"Hire one companion";
    case Goal::Key: return ko ? L"\uc218\uc601\uc7a5 \ubc14\ub2e5 \uc5f4\uc1e0 \ucc3e\uae30" : L"Find the pool key";
    case Goal::Outfit: return ko ? L"\uc637\uc7a5\uc5d0\uc11c \ud0d0\ud5d8\ubcf5 \uc785\uae30" : L"Get expedition kit";
    case Goal::Guns: return ko ? L"\ud574\ubcc0\uc5d0\uc11c \uad8c\ucd1d \ucc3e\uae30" : L"Find beach pistols";
    case Goal::Gate: return ko ? L"\uc708\uc2a4\ud134\uc5d0\uac8c \ub3cc\uc544\uac00\uae30" : L"Return to Winston";
    case Goal::Cave: return ko ? L"\uc124\uc0b0 \ub3d9\uad74\ub85c \ub4e4\uc5b4\uac00\uae30" : L"Enter the cave";
    case Goal::Wall: return ko ? L"\ub9cc\ub9ac\uc7a5\uc131\uc73c\ub85c \ucd9c\ubc1c\ud558\uae30" : L"Enter the Great Wall";
    case Goal::Neighbour: return ko ? L"\uc2f1\uae00\ubc99\uae00 \uc8fc\ubbfc\uacfc \ub300\ud654" : L"Chat with the villager";
    case Goal::Auditions: return ko ? L"\ub9c8\uc744 \uc624\ub514\uc158" : L"Village auditions";
    case Goal::Report: return ko ? L"\uc708\uc2a4\ud134\uc758 \uc624\ub514\uc158 \uc18c\uc2dd" : L"Winston\u2019s casting news";
    case Goal::Errand: return ko ? L"\uc9c0\uc5ed \uc758\ub8b0" : L"Local errand";
    case Goal::Site: return ko ? L"\uacf5\uc0ac \ud604\uc7a5 \ubc18\uc7a5 \ub9cc\ub098\uae30" : L"Meet the foreman";
    }
    return L"";
}

const wchar_t* where(const Pin& pin, bool ko) {
    switch(pin.goal) {
    case Goal::StudyExit: return ko ? L"2\uce35 \uc11c\uc7ac \ucd9c\uad6c" : L"Upstairs study door";
    case Goal::Phone: return ko ? L"\uce68\uc2e4 \ucc45\uc0c1 \uc704" : L"Bedroom desk";
    case Goal::Town: case Goal::Outfit: return ko ? L"\uc11c\uc7ac \ub3d9\ucabd \uc637\uc7a5" : L"East wardrobe";
    case Goal::Inn: return ko ? L"A37 \ub2e4\ub9ac \uac74\ub108 \uccab \uc88c\ud68c\uc804" : L"A37 \u00b7 Left after bridge";
    case Goal::Key: return ko ? L"\uc800\ud0dd \uc218\uc601\uc7a5" : L"Manor pool";
    case Goal::Guns: return ko ? L"\ubd81\ub3d9\ucabd \uc808\ubcbd \uc544\ub798" : L"Below the NE cliff";
    case Goal::Gate: return ko ? L"\ud574\uc548 \ub108\uba38 \uc0b0\uae38 \uc785\uad6c" : L"Foot of the hill";
    case Goal::Cave: case Goal::Wall: return ko ? L"\ub208 \ub36e\uc778 \uc0b0\uae38 \uc704" : L"Up the snowy track";
    default: return pin.name;
    }
}

void panel(Layer& l, const Page& page, int sel, int w) {
    const bool ko = page.ko;
    const int h = l.h, m = std::max(8,h/40), row = std::max(14,h*49/1000);
    const auto f = l.f_small;
    rect(l,0,0,w,h,0xfc101b24);
    rect(l,w-1,0,1,h,0xff394852);
    text(l,ko?L"\ub77c\ub77c\uc758 \uc9d1":L"Lara\u2019s Home",l.f_big,m,2*m,0,paper);
    int y = 3*m+row;
    auto section = [&](bool small) {
        rect(l,m,y-row*2/3,w-2*m,1,0xff344550);
        badge(l,m+row/3,y+row/5,row*2/5,small);
        text(l,small ? (ko?L"\uc11c\ube0c \ud018\uc2a4\ud2b8":L"SIDE QUESTS") : (ko?L"\uba54\uc778 \ud018\uc2a4\ud2b8":L"MAIN QUEST"),
             f,m+row,y+row/5,0,small?mint:gold);
        if(small && page.errands && w>=h*42/100) {
            wchar_t tally[32];
            swprintf_s(tally,ko?L"\uc9c0\uc5ed %d/4":L"Local %d/4",page.errands);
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
    if (i==page.count && !page.needsGuns)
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
    if(boardAvailable)text(l,ko?L"V   \ucf58\ud2f0 \ubcf4\uae30":L"V   Storyboard",f,w-m,h-row*3-m+row/3,2,mint);
    rect(l,m,h-row*3-m-row/3,w-2*m,1,0xff344550);
    text(l,ko?L"R   \uc800\uc7a5 / \ubd88\ub7ec\uc624\uae30":L"R   Save / Load",f,m,h-row*3-m+row/3,0,gold);
    text(l,ko?L"Tab   \ub2e4\uc74c \ubaa9\ud45c":L"Tab   Next objective",f,m,h-row*2-m,0,muted);
    text(l,ko?L"Space   \ub0b4 \uc704\uce58":L"Space   Centre on Lara",f,m,h-row-m,0,muted);
}

// Keep the player's arrow readable at short range. A thin leader connects
// displaced badges to the true point. Distant main goals hug the map edge.
void pins(Layer& l, const Page& page, int sel, const trmap::View& v, int left) {
    const int r=std::max(9,l.h/68), margin=r*2;
    const double mid=(l.w+left)*.5;
    const int maxX=(l.w-left)/2-margin, maxY=l.h/2-std::max(24,l.h/16)-3*r;
    if (maxX<1 || maxY<1) return;
    const double lx=mid+(v.lara_x-v.cx)*v.ppu-left*.5, ly=l.h*.5+(v.cz-v.lara_z)*v.ppu;
    const bool pair=page.count>1 && !side(page.pins[1].goal);
    int firstX=-1000, firstY=-1000;
    for (int j=page.count-1; j>=-1; --j) {
        if (j==sel) continue;
        const int i=j<0?sel:j;
        const Pin& pin=page.pins[i];
        const bool minor=side(pin.goal);
        double dx=(pin.x-v.cx)*v.ppu-left*.5, dy=(v.cz-pin.z)*v.ppu;
        const double scale=std::max(std::abs(dx)/maxX,std::abs(dy)/maxY);
        if (scale>1 && minor && i!=sel) continue;
        const bool edge=scale>1;
        if (edge) { dx/=scale; dy/=scale; }
        int x=int(std::round(mid+dx)), y=int(std::round(l.h*.5+dy));
        const int size=minor && i!=sel ? r*3/4 : r;
        if (!edge && std::hypot(x-lx,y-ly)<r+std::max(13.,l.h*.023)) {
            const int lift = y>4*r ? -r*3 : r*3;
            rect(l,x,y+std::min(0,lift),1,std::abs(lift),minor?0xff61e9cd:0xffffc64c);
            y+=lift;
        }
        // From the inn both hires are almost due south. Separate their
        // edge pins along the rim, retaining the actual bearing for each arrow.
        if (!minor && edge && std::abs(x-firstX)<5*r && std::abs(y-firstY)<3*r) {
            if (std::abs(dy)>=maxY-1) x=firstX+(firstX>left+8*r?-5:5)*r;
            else y=firstY+(firstY>l.h/2?-4:4)*r;
        }
        if (!minor) { firstX=x; firstY=y; }
        if (edge) {
            const double k=r/std::hypot(dx,dy);
            trmap::arrow(l.pix,l.w,l.h,x+dx*k,y+dy*k,std::atan2(dx,-dy),
                         r*.85,minor?.4f:1.f,minor?.94f:.78f,minor?.8f:.25f);
        }
        badge(l,x,y,size,minor,i==sel);
        if (pair && !minor) {
            wchar_t letter[]={wchar_t(L'A'+i),0};
            text(l,letter,l.f_small,x+(x>l.w-4*r?-1:1)*(r+6),y,1,gold);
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

void mini(Layer& l, const Page& page, const Pose& p, double rot, double ppu) {
    const int r=std::max(5,l.w/32);
    const double c=l.w*.5, rim=c-r-4, cs=std::cos(rot), sn=std::sin(rot);
    for (int i=page.count-1; i>=0; --i) {
        const auto& pin=page.pins[i];
        const double u=(pin.x-p.x)*ppu, v=(p.z-pin.z)*ppu;
        const double d=std::hypot(u,v);
        if (d>rim && side(pin.goal)) continue;
        const double k=d>rim?rim/d:1.;
        badge(l,int(std::round(c+k*(u*cs+v*sn))),int(std::round(c+k*(v*cs-u*sn))),r,side(pin.goal));
    }
}

void draw_veh_dot(Layer& l, int x, int y, int r, uint32_t col, bool square, bool crossed) {
    for (int dy = -r - 1; dy <= r + 1; ++dy) {
        const int py = y + dy;
        if (py < 0 || py >= l.h) continue;
        for (int dx = -r - 1; dx <= r + 1; ++dx) {
            const int px = x + dx;
            if (px < 0 || px >= l.w) continue;
            const bool in = square ? (std::abs(dx) <= r && std::abs(dy) <= r) : (dx * dx + dy * dy <= r * r);
            const bool border = square ? (std::abs(dx) == r + 1 || std::abs(dy) == r + 1)
                                       : (dx * dx + dy * dy <= (r + 1) * (r + 1) && !in);
            if (border) l.pix[py * l.w + px] = ink;
            else if (in) {
                const bool xline = crossed && (std::abs(std::abs(dx) - std::abs(dy)) <= 1);
                l.pix[py * l.w + px] = xline ? 0xffff3838u : col;
            }
        }
    }
}

void vehicle_pins(Layer& l, const trmap::View& v, int left) {
    const auto vp = trmod::veh_rt::snapshot_map_pins();
    if (vp.count <= 0) return;
    const int r = std::max(6, l.h / 92);
    const double mid = (l.w + left) * 0.5;
    for (int i = 0; i < vp.count; ++i) {
        const auto& pin = vp.pins[i];
        const double wx = pin.x_blk * 1024.0, wz = pin.z_blk * 1024.0;
        const int x = static_cast<int>(std::round(mid + (wx - v.cx) * v.ppu - left * 0.5));
        const int y = static_cast<int>(std::round(l.h * 0.5 + (v.cz - wz) * v.ppu));
        if (x < left + r || x >= l.w - r || y < r || y >= l.h - r) continue;
        const uint32_t col = 0xff000000u | (static_cast<uint32_t>(pin.paint[0]) << 16) |
                             (static_cast<uint32_t>(pin.paint[1]) << 8) | static_cast<uint32_t>(pin.paint[2]);
        const bool is_garage = (pin.kind == trmod::veh_rt::MapPinKind::ManorGarage ||
                                pin.kind == trmod::veh_rt::MapPinKind::Coachworks);
        draw_veh_dot(l, x, y, is_garage ? r + 1 : r, col, is_garage, pin.wrecked);
        if (pin.label[0]) {
            wchar_t wlbl[40];
            swprintf_s(wlbl, L"%hs", pin.label);
            text(l, wlbl, l.f_small, x, y - r - 8, 1, is_garage ? gold : paper);
        }
    }
}

void vehicle_mini(Layer& l, const Pose& p, double rot, double ppu) {
    const auto vp = trmod::veh_rt::snapshot_map_pins();
    if (vp.count <= 0) return;
    const int r = std::max(4, l.w / 42);
    const double c = l.w * 0.5, rim = c - r - 4, cs = std::cos(rot), sn = std::sin(rot);
    for (int i = 0; i < vp.count; ++i) {
        const auto& pin = vp.pins[i];
        const double u = (pin.x_blk * 1024.0 - p.x) * ppu;
        const double v = (p.z - pin.z_blk * 1024.0) * ppu;
        const double d = std::hypot(u, v);
        if (d > rim && pin.kind != trmod::veh_rt::MapPinKind::TrialCheckpoint) continue;
        const double k = (d > rim) ? (rim / d) : 1.0;
        const uint32_t col = 0xff000000u | (static_cast<uint32_t>(pin.paint[0]) << 16) |
                             (static_cast<uint32_t>(pin.paint[1]) << 8) | static_cast<uint32_t>(pin.paint[2]);
        const bool is_garage = (pin.kind == trmod::veh_rt::MapPinKind::ManorGarage ||
                                pin.kind == trmod::veh_rt::MapPinKind::Coachworks);
        draw_veh_dot(l, static_cast<int>(std::round(c + k * (u * cs + v * sn))),
                     static_cast<int>(std::round(c + k * (v * cs - u * sn))), r, col, is_garage, pin.wrecked);
    }
}
} // namespace guide
