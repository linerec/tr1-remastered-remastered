// Optional private storyboard. The live player runs on the map thread only.
// The test channel renders the same player off-screen without taking focus.
namespace review {
bool show=false,testing=false;
volatile LONG showing=0;
boards::Board data;
int drawn=-1;
bool wasPaused=false;
std::mutex testLock;

void path(wchar_t (&s)[MAX_PATH]){
    swprintf_s(s,L"%ls\\home.trsb",module_dir());
}
bool exists(){
    wchar_t s[MAX_PATH];path(s);
    return GetFileAttributesW(s)!=INVALID_FILE_ATTRIBUTES;
}
void close(){
    if(!show)return;
    boards::audio().stop();
    show=testing=false;
    InterlockedExchange(&showing,0);
    data=boards::Board{};
}
bool open(bool test){
    if(show)return false;
    wchar_t s[MAX_PATH];path(s);
    FILE* file=nullptr;
    if(_wfopen_s(&file,s,L"rb") || !file)return false;
    bool ok=false;
    try{ok=data.load(file);}catch(...){ok=false;}
    fclose(file);
    if(!ok){data=boards::Board{};log("board: invalid package");return false;}
    drawn=-1;testing=test;show=true;
    if(!test)InterlockedExchange(&showing,1);
    boards::audio().start(data.pcm,test);
    log("board: open %d cuts, %d frames, %d stereo samples, test %d",
        data.h.cuts,data.h.frames,int(data.pcm.size()/2),int(test));
    return true;
}
void key(UINT vk){
    if(!show)return;
    if(vk=='V' || vk==VK_ESCAPE){close();return;}
    auto v=boards::audio().view();
    int i=data.index(v.frame);
    if(vk==VK_SPACE || vk==VK_RETURN)boards::audio().toggle();
    if(vk==VK_HOME)boards::audio().seek(0,false);
    if(vk==VK_LEFT || vk==VK_RIGHT){
        i=std::min(std::max(i+(vk==VK_RIGHT?1:-1),0),data.h.cuts-1);
        boards::audio().seek(data.cuts[i].start,v.paused);
    }
    drawn=-1;
}
void paint(Layer& l,bool ko,boards::Transport::View v){
    using namespace guide;
    const int f=v.frame,i=data.index(f);
    const auto& h=data.h;
    const auto& cue=data.cuts[i];
    const int w=l.w,b=l.h,m=b/32;
    const int ph=std::min(b*84/100,w*9/16),pw=ph*16/9;
    const int top=(b-ph)/2,left=(w-pw)/2;
    rect(l,0,0,w,b,0xff0b1016);
    BITMAPINFO info{};
    auto& bi=info.bmiHeader;
    bi.biSize=sizeof(bi);bi.biWidth=h.width;bi.biHeight=-h.height;
    bi.biPlanes=1;bi.biBitCount=32;bi.biCompression=BI_RGB;
    const int sx=cue.panel%2,sy=cue.panel/2%2;
    SetStretchBltMode(l.mem,HALFTONE);SetBrushOrgEx(l.mem,0,0,nullptr);
    StretchDIBits(l.mem,left,top,pw,ph,sx*h.width/2+1,sy*((h.height+1)/2)+1,
        h.width/2-2,h.height/2-2,data.pixels.data()+(cue.panel/4)*h.width*h.height,
        &info,DIB_RGB_COLORS,SRCCOPY);
    GdiFlush();
    for(int y=top;y<top+ph;++y)for(int x=left;x<left+pw;++x)l.pix[y*w+x]|=0xff000000;
    const int y=top/2;
    wchar_t s[160];
    swprintf_s(s,L"%02d / %02d    %ls",i+1,h.cuts,ko?cue.ko:cue.en);
    text(l,s,l.f_small,m,y,0,paper);
    swprintf_s(s,L"%02d:%02d.%02d   /   %02d:%02d",f/1800,f/30%60,f%30,h.frames/1800,h.frames/30%60);
    text(l,s,l.f_small,w-m,y,2,muted);
    const int alpha=data.track[f].title;
    if(alpha){
        text(l,ko?h.ko:h.en,l.f_big,w/2,b/2,1,RGB(255,241,205));
    }
    const int base=top+ph;
    const boards::Cue* line=nullptr;
    for(auto& row:data.lines)if(f>=row.start && f<row.end)line=&row;
    if(line){
        const wchar_t* sub=ko?line->ko:line->en;
        SIZE size{};SelectObject(l.tdc,l.f_big);
        GetTextExtentPoint32W(l.tdc,sub,int(wcslen(sub)),&size);
        text(l,sub,size.cx>w-2*m?l.f_small:l.f_big,w/2,(base+b)/2,1,paper);
    }else{
        const wchar_t* hint=ko?L"Space   \uc77c\uc2dc \uc815\uc9c0       \u2190  \u2192   \ucef7 \uc774\ub3d9       Esc   \uc9c0\ub3c4":
                               L"Space   Pause       Left / Right   Cut       Esc   Map";
        if(v.paused)hint=ko?L"Space   \uc7ac\uc0dd       \u2190  \u2192   \ucef7 \uc774\ub3d9       Esc   \uc9c0\ub3c4":
                             L"Space   Play       Left / Right   Cut       Esc   Map";
        if(v.ended)hint=ko?L"Space   \ucc98\uc74c\ubd80\ud130       Esc   \uc9c0\ub3c4":L"Space   Replay       Esc   Map";
        text(l,hint,l.f_small,w/2,(base+b)/2,1,muted);
    }
    if(v.paused)text(l,v.ended?(ko?L"\ub05d":L"END"):(ko?L"\uc77c\uc2dc \uc815\uc9c0":L"PAUSED"),l.f_small,w/2,y,1,gold);
    rect(l,0,b-3,w,3,0xff39434b);
    rect(l,0,b-3,(f+1)*w/h.frames,3,0xffdeb368);
}
void command(const char* cmd){
    std::lock_guard<std::mutex> lock(testLock);
    if(!strcmp(cmd,"open")){
        if(!g_open && !show)open(true);
    }
    if(!testing || !show)return;
    int f;
    if(sscanf_s(cmd,"frame %d",&f)==1 && f>=0 && f<data.h.frames)boards::audio().seek(f,true);
    if(!strcmp(cmd,"next"))key(VK_RIGHT);
    if(!strcmp(cmd,"prev"))key(VK_LEFT);
    if(!strcmp(cmd,"pause"))key(VK_SPACE);
    if(!strcmp(cmd,"restart"))key(VK_HOME);
    if(!strcmp(cmd,"close")){key(VK_ESCAPE);log("board: closed");return;}
    auto v=boards::audio().view();
    log("board: %s F%d cut %d pause %d score %d samples %d",cmd,v.frame,data.index(v.frame)+1,
        int(v.paused),int(data.track[v.frame].score),boards::audio().delivered.load());
}
} // namespace review
