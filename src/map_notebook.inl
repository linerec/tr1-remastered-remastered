// Map thread only. The hook posts edges; tests use an independent panel.
namespace shelf {
struct Panel {
    bool visible=false,confirm=false;
    unsigned generation=0;
    int index=0;
    std::vector<archive::Header> files;
    bool key(UINT vk){
        if(!visible){
            if(vk!='R')return false;
            auto& chan=archive::channel();
            std::wstring directory;
            {
                std::lock_guard<std::mutex> hold(chan.lock);
                directory=chan.directory;generation=chan.generation;
            }
            if(directory.empty())return false;
            files=archive::list(directory);
            index=0;confirm=false;visible=true;
        }else if(vk==VK_ESCAPE || vk=='R'){
            if(confirm)confirm=false;
            else visible=false;
        }else if(vk==VK_RETURN){
            if(index && !confirm)confirm=true;
            else {
                const auto id=index ? files[index-1].id : archive::create;
                visible=confirm=false;
                return archive::channel().post(generation,id);
            }
        }else if(!confirm){
            if(vk==VK_UP || vk=='W')index=index ? index-1 : int(files.size());
            if(vk==VK_DOWN || vk=='S')index=index<int(files.size()) ? index+1 : 0;
        }
        return false;
    }
    void paint(Layer& l,bool ko)const{
        if(!visible)return;
        using namespace guide;
        const int x=l.w/5, w=l.w-2*x, h=l.h, m=std::max(9,h/33);
        const int line=h/9, top=h/10;
        auto fill=[&](int y,int height,uint32_t colour){rect(l,x,y,w,height,colour);};
        auto say=[&](const wchar_t* s,int y,COLORREF c){text(l,s,l.f_small,x+m,y,0,c);};
        rect(l,x-2,top-2,w+4,h-2*top+4,0xff395363);
        fill(top,h-2*top,0xff0b141d);
        fill(top,3,0xffffc64c);
        text(l,ko?L"\ub77c\ub77c\uc758 \uc9d1   /   \uc800\uc7a5\uacfc \ubd88\ub7ec\uc624\uae30":L"Lara\u2019s Home   /   Save and load",
             l.f_big,x+m,top+line/2,0,paper);
        int y=top+line;
        int start=std::max(0,index-4);
        for(int i=start;i<=int(files.size()) && i<start+5;++i,y+=line){
            const bool chosen=i==index;
            fill(y,line-1,chosen?0xff233c48:0xff12212d);
            if(chosen)rect(l,x,y,4,line-1,0xffffc64c);
            if(i==0){
                say(ko?L"\uc0c8 \uae30\ub85d \uc800\uc7a5":L"Create a new save",y+line/3,chosen?gold:paper);
                say(ko?L"\uc774\uc804 \uae30\ub85d\uc740 \uadf8\ub300\ub85c \ub0a8\uc2b5\ub2c8\ub2e4.":L"Your earlier saves are kept.",y+line*2/3,muted);
                continue;
            }
            const auto& a=files[i-1];
            FILETIME stamp{DWORD(a.id),DWORD(a.id>>32)},local{};
            SYSTEMTIME t{};
            FileTimeToLocalFileTime(&stamp,&local);FileTimeToSystemTime(&local,&t);
            wchar_t s[116];
            swprintf_s(s,L"%04u-%02u-%02u     %02u:%02u:%02u       %ls %d",t.wYear,t.wMonth,t.wDay,
                t.wHour,t.wMinute,t.wSecond,ko?L"\uad6c\uc5ed":L"Room",a.room);
            say(s,y+line/3,chosen?gold:paper);
            swprintf_s(s,ko?L"%u\uc77c\ucc28  %02u:%02u     \uccb4\ub825 %d%%     \uc9c0\uc5ed \uc758\ub8b0 %d":
                L"Day %u  %02u:%02u     HP %d%%     Local jobs %d",
                a.minute/1440+1,(a.minute/60)%24,a.minute%60,(a.hp+9)/10,a.done);
            say(s,y+line*2/3,muted);
        }
        const int foot=h-top-line;
        if(confirm){
            say(ko?L"\ubd88\ub7ec\uc624\uba74 \uc800\uc7a5\ud558\uc9c0 \uc54a\uc740 \uc9c4\ud589\uc744 \uc783\uc2b5\ub2c8\ub2e4.":L"Loading discards unsaved progress.",foot+line/3,gold);
            say((keys::name(L"Enter",keys::PadA)+(ko?L"   \ubd88\ub7ec\uc624\uae30       ":L"   Load save       ")+keys::name(L"Esc",keys::PadB)+(ko?L"   \ucde8\uc18c":L"   Cancel")).c_str(),foot+line*2/3,paper);
        }else{
            wchar_t s[90];
            swprintf_s(s,ko?L"%d / %d      \u2191 \u2193   \uc120\ud0dd       %ls   \ud655\uc778       %ls   \uc9c0\ub3c4":L"%d / %d      \u2191 \u2193   Select      %ls   OK      %ls   Map",
                index+1,int(files.size())+1,keys::name(L"Enter",keys::PadA).c_str(),keys::name(L"Esc",keys::PadB).c_str());
            say(s,foot+line/2,mint);
        }
    }
};
Panel livePanel,testPanel;
volatile LONG pending=0,showing=0;
}
