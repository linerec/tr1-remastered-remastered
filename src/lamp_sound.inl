// One metal bearing under strain and two bands of moving air. Control writes
// continuous targets, the mixer takes the edges off changes between packets.
struct Sound {
    std::atomic<float> ring{0},flutter{0},sputter{0};
    std::atomic<bool> gust{false},pane{false};
} sound;
void audio(short* out,int n){
    static float hiss=0,low=0,air=0,whistle=0,phase=0,creak=0;
    static unsigned rnd=1234567;
    static int wind=0,glass=0;
    if(sound.pane.exchange(false))glass=32500;
    if(sound.gust.exchange(false))wind=58400;
    const float rub=sound.ring.load(),flame=sound.flutter.load(),end=sound.sputter.load();
    if(!glass && !wind && !rub && !flame && creak<.001f && air<.001f)return;
    const float gain=sound_volume(false);
    for(int i=0;i<n;++i){
        rnd=1664525*rnd+1013904223;
        float noise=(rnd>>8)/8388608.f-1;
        hiss+=.29f*(noise-hiss);
        low+=.042f*(noise-low);
        whistle+=.008f*(noise-whistle);
        air+=.001f*(flame-air);
        creak+=.0013f*(rub-creak);
        phase+=.000142476f*(614+282*creak+28*hiss);
        if(phase>6.2831853f)phase-=6.2831853f;
        float metal=creak*(sinf(phase)*331+sinf(phase*3)*107+hiss*350);
        float fire=air*((hiss-low)*157+low*431)+end*low*2550;
        float breath=0;
        if(wind){breath=sinf(wind*.000053794f)*3850*whistle;--wind;}
        float pane=0;
        if(glass){
            const float t=float((32500-glass--)%9500);
            const float fade=(glass/32500.f)*(1-t/9500.f);
            pane=fade*fade*((sinf(t*.178f)+.56f*sinf(t*.238f))*1800.f+noise*(t<110?1350.f:24.f));
        }
        const float sample=(metal+fire+breath+pane)*gain;
        for(int c=0;c<2;++c)out[2*i+c]=short(std::clamp(out[2*i+c]+sample,-32767.f,32767.f));
    }
}
