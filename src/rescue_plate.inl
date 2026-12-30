// The blank strip below the museum card holds a second enamel and ten
// separate number slips. A better throw changes no texture.
void stationPlate(Mesh& m,Part part) {
    if (part==Station) {
        m.with(bronze).plate(-342,-64,342,64,-5,4,9,2);
        m.with(brass).plate(-337,-59,337,59,4,7,6,2);
        label(m,0,0,8,664,108,6,1030,1000,162);
    } else label(m,0,0,9,31,46,8+64.f*(part-Digit),1202,51,74);
}
void corrected(trmod::paint::Canvas& c,bool ko) {
    using trmod::paint::Canvas;
    c.text(ko?L"\ud0b9\uc2a4\ubbf8\uc5b4 \uad6c\uba85\uc815   1911\ub144   42\uba85 \uad6c\uc870":L"Kingsmere lifeboat, 1911. Saved forty-two.",
        ko?L"Malgun Gothic":L"Segoe Print",ko?43.f:38.f,0xff254051,0,799,1014,Canvas::CENTRE,true);
}
void stationPrint(trmod::paint::Canvas& c,bool ko) {
    using trmod::paint::Canvas;
    const auto font=ko?L"Malgun Gothic":L"Georgia";
    constexpr uint32_t cream=0xffffe8ab,ink=0xff093538;
    c.box(0,1026,1013,171,ink);
    const bool done=rescue::board>=0;
    c.text(ko?(done?L"42\uba85 \uad6c\uc870":L"41\uba85 \uad6c\uc870"):(done?L"Saved forty-two":L"Saved forty-one"),
        font,58,cream,12,1044,530,Canvas::CENTRE,true);
    c.text(ko?L"\uc81c7\ud638    \u00b7    1911\ub144":L"KINGSMERE     \u00b7     No. 7     \u00b7     1911",font,24,cream,16,1130,530,Canvas::CENTRE);
    c.line(554,1042,554,1182,cream,2);
    c.text(ko?L"\ub9e4\uc6d4 \uccab \uc77c\uc694\uc77c   9\uc2dc 30\ubd84":L"First Sunday   \u00b7   9.30",font,34,cream,570,1040,417,Canvas::CENTRE,true);
    c.text(ko?L"\ucd5c\uc7a5 \uac70\ub9ac":L"Best cast",font,34,cream,565,1115,184,Canvas::CENTRE);
    c.text(L"m",font,36,cream,944,1112,55,Canvas::CENTRE);
    c.box(0,1199,660,81,ink);
    for (int i=0;i<10;++i) {
        wchar_t n[]={wchar_t(L'0'+i),0};
        c.text(n,font,54,cream,8+64.f*i,1204,51,Canvas::CENTRE,true);
    }
    c.box(862,1156,7,7,cream);
}
