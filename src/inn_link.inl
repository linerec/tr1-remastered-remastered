// Only the tiny display in the Home set uses this optional video path.
// The disc movie stays in FMV. Read a muted window in memory once, off the
// render thread. Older installs can still run the whole scene on audio alone.
namespace inn_link {
constexpr int width=192, height=132, frames=43, stride=width*height*4;
std::vector<uint8_t> pixels;
std::atomic<bool> ready{false};
struct Callbacks {
    size_t (*read)(void*,size_t,size_t,void*);
    int (*seek)(void*,int64_t,int);
    int (*close)(void*);
};
bool read_link(HMODULE lib,FILE* input){
    using Open=int(*)(void*,void*,Callbacks);
    using Read=int(*)(void*,char*,int);
    using Info=void(*)(void*,int*,int*,double*,int*);
    using Close=void(*)(void*);
    using Check=int(*)(void*);
    auto openFile=reinterpret_cast<Open>(GetProcAddress(lib,"tf_open_callbacks"));
    auto video=reinterpret_cast<Read>(GetProcAddress(lib,"tf_readvideo"));
    auto info=reinterpret_cast<Info>(GetProcAddress(lib,"tf_videoinfo"));
    auto closeFile=reinterpret_cast<Close>(GetProcAddress(lib,"tf_close"));
    auto hasVideo=reinterpret_cast<Check>(GetProcAddress(lib,"tf_hasvideo"));
    if(!openFile || !video || !info || !closeFile || !hasVideo)return false;
    // Theorafile x64 opaque handle, 1328 bytes for the supported Windows ABI.
    alignas(16) uint8_t stream[4096]{};
    Callbacks callbacks{
        [](void* p,size_t s,size_t n,void* h){return fread(p,s,n,static_cast<FILE*>(h));},
        [](void* h,int64_t pos,int origin){return _fseeki64(static_cast<FILE*>(h),pos,origin);},
        nullptr
    };
    if(openFile(input,stream,callbacks)!=0)return false;
    struct Finish { Close end; void* data; ~Finish(){end(data);} } finish{closeFile,stream};
    if(!hasVideo(stream))return false;
    int w=0,h=0,fmt=0;
    double fps=0;
    info(stream,&w,&h,&fps,&fmt);
    if(w!=1920 || h!=720 || fmt!=0 || !(fps>14.95 && fps<15.05))return false;
    std::vector<uint8_t> src(w*h*3/2);
    pixels.resize(stride*frames);
    // Map the four corners of the original LCD into the new prop. Keep one
    // continuous shot within the display. The soundtrack has its own clock.
    auto sat=[](int c){return uint8_t(c<0 ? 0 : c>255 ? 255 : c);};
    if(!video(stream,reinterpret_cast<char*>(src.data()),int(68.12*fps)))return false;
    for(int i=0;i<frames;++i){
        video(stream,reinterpret_cast<char*>(src.data()),1);
        for(int y=0;y<height;++y)for(int x=0;x<width;++x){
            const float u=float(x)/width,v=float(y)/height;
            const int a=int(1229+227*u-19*v-4*u*v), b=int(363+38*u+150*v+19*u*v);
            const int chroma=w*h + (b/2)*(w/2)+a/2;
            const int l=298*(int(src[b*w+a])-16), cb=src[chroma]-128, cr=src[chroma+w*h/4]-128;
            auto p=pixels.data()+stride*i+4*(y*width+x);
            p[0]=sat((l+409*cr+128)>>8);
            p[1]=sat((l-100*cb-208*cr+128)>>8);
            p[2]=sat((l+516*cb+128)>>8);
            p[3]=255;
        }
    }
    return true;
}
DWORD WINAPI load_movie(void* ref){
    wchar_t path[MAX_PATH]{};
    bool ok=false;
    if(swprintf_s(path,L"%s\\trr_video\\libtheorafile.dll",module_dir())>0){
        HMODULE lib=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(lib){
            if(swprintf_s(path,L"%s\\FMV\\HD\\CAFE.OGV",module_dir())>0){
                FILE* f=nullptr;
                if(!_wfopen_s(&f,path,L"rb")){
                    try { ok=read_link(lib,f); } catch (...) {}
                    fclose(f);
                }
            }
            FreeLibrary(lib);
        }
    }
    if(ok)ready.store(true,std::memory_order_release);
    else pixels.clear();
    if(cfg_testing())log("Home: counter video %s",ok?"ready":"audio only");
    FreeLibraryAndExitThread(static_cast<HMODULE>(ref),0);
}
void prepare(){
    static bool tried=false;
    if(tried)return;
    tried=true;
    HMODULE self=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&load_movie),&self))return;
    HANDLE worker=CreateThread(nullptr,0,load_movie,self,0,nullptr);
    if(worker)CloseHandle(worker);
    else FreeLibrary(self);
}
}
