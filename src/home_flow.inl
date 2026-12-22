// Included from proxy.cpp after patch_call. The original front end owns
// movie playback, module changes and both New Game initialisers.
namespace campaign {
using Film=int(__fastcall*)(const char*);
using Run=int(__fastcall*)(int);
using Title=int(__fastcall*)();
uint8_t* second=nullptr;
bool enteringWall=false;

std::wstring marker(bool create){
    if(cfg_testing())return {};
    wchar_t root[MAX_PATH]{};
    DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if(!length || length>MAX_PATH-50)return {};
    std::wstring dir=std::wstring(root)+L"\\TRR";
    if(create && !CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return {};
    return dir+L"\\TR1.complete";
}
void loadCompletion(){
    if(cfg_testing() || story::state().earned)return;
    const auto file=marker(false);
    if(file.empty())return;
    HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return;
    char bytes[8]{};DWORD n=0;
    if(ReadFile(h,bytes,sizeof(bytes),&n,nullptr) && n==8 && !memcmp(bytes,"TRR1-END",8))story::state().earned=true;
    CloseHandle(h);
}
int __fastcall finale(const char* name){
    int result=reinterpret_cast<Film>(g_base+0x73a60)(name);
    if(_stricmp(name,"END.FMV") || *reinterpret_cast<int*>(g_base+tr1::RVA_LEVEL_NUMBER)!=15)return result;
    story::state().earned=true;
    const auto file=marker(true);
    if(!file.empty()){
        HANDLE h=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h!=INVALID_HANDLE_VALUE){
            DWORD n=0;
            if(!WriteFile(h,"TRR1-END",8,&n,nullptr) || n!=8)log("story: could not record completion");
            CloseHandle(h);
        }else if(GetLastError()!=ERROR_FILE_EXISTS)log("story: completion in memory only");
    }
    return result;
}
bool showCafe(){
    log("story: starting CAFE at the town hall");
    auto film=reinterpret_cast<Film>(g_base+0x73a60);
    film("CAFE.FMV");
    log("story: CAFE returned to Home");
    return true;
}
int __fastcall opening(const char* name){
    if(!_stricmp(name,"CAFE.FMV") && story::state().consumeCafe()){
        log("story: CAFE already shown, continue with SNOW");
        return 0;
    }
    return reinterpret_cast<Film>(g_base+0x73a60)(name);
}
int __fastcall title2(){
    if(!enteringWall)return reinterpret_cast<Title>(second+0x75060)();
    enteringWall=false;
    // Same reset and option as the TR2 passport's first adventure.
    reinterpret_cast<void(__fastcall*)()>(second+0x67a60)();
    log("story: TR2 New Game, The Great Wall");
    return 1;
}
bool prepareWall(){
    auto mod=GetModuleHandleW(L"tomb2.dll");
    if(!mod)return false;
    if(second)return second==reinterpret_cast<uint8_t*>(mod);
    static const uint8_t expected[]={
        0xc9,0x1e,0x8f,0xe7,0x52,0xd7,0x65,0xf0,0xee,0x6b,0x52,0xbf,0x0c,0xc5,0x01,0x6c,
        0x33,0xee,0x9d,0x85,0x0f,0xe0,0x01,0x27,0x2f,0x17,0xa3,0x02,0xc6,0x25,0x3d,0x1a};
    wchar_t path[MAX_PATH]{};uint8_t actual[32]{};
    DWORD n=GetModuleFileNameW(mod,path,MAX_PATH);
    auto base=reinterpret_cast<uint8_t*>(mod);
    if(!n || n>=MAX_PATH || !sha256_file(path,actual) || memcmp(actual,expected,32) ||
       !patch_call(base+0x787de,base+0x75060,reinterpret_cast<void*>(&title2))){
        log("story: unsupported TR2, staying in Home");return false;
    }
    second=base;
    return true;
}
int __fastcall level(int number){
    auto& s=story::state();
    int result=0;
    s.resuming=s.reloading=false;
    for(;;){   // (again while the map editor reloads the level in place, editor.h)
        if(number==0){loadCompletion();s.reset(false);}
        if(number!=1)s.suppress=false;
        editor_level_starting(number);
        result=reinterpret_cast<Run>(g_base+0x17180)(number);
        if(number==0 && s.reloading){
            s.reloading=false;
            s.resuming=true;
            continue;
        }
        s.resuming=false;
        if(!editor_reload_take(number))break;
    }
    if(number==0 && s.returned(result)==story::Exit::wall){
        auto ifc=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_IFACE_PTR);
        if(ifc && second){
            // The game's own game-selection callback queues the switch for
            // after TR1 has released its level and returned to tomb123.
            enteringWall=true;
            reinterpret_cast<void(__fastcall*)(int)>(*reinterpret_cast<void**>(ifc+tr1::IFACE_CB_SET_GAME))(1);
            log("story: returning control to the launcher for TR2");
            return 0x180;
        }
        return 0x100;
    }
    return result;
}
void install(){
    auto& s=story::state();
    if(!cfg_int(L"quests",L"enabled",1) || !cfg_int(L"quests",L"prologue",1))return;
    if(!patch_call(g_base+0x43c56,g_base+0x17180,reinterpret_cast<void*>(&level)) ||
       !patch_call(g_base+0x171da,g_base+0x73a60,reinterpret_cast<void*>(&opening)) ||
       !patch_call(g_base+0x17a9d,g_base+0x73a60,reinterpret_cast<void*>(&finale)))return;
    s.wallReady=prepareWall;s.callFilm=showCafe;s.installed=true;
}
}
