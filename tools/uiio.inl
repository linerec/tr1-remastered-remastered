// Pictures for tools/uiview.cpp: a game picture behind, what the mod draws over it, a file.
#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

namespace uiio {
using namespace Gdiplus;
inline void start() { GdiplusStartupInput in; static ULONG_PTR token = 0; GdiplusStartup(&token, &in, nullptr); }
inline std::wstring wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
inline bool encoder(const wchar_t* mime, CLSID* id) {
    UINT n = 0, size = 0;
    GetImageEncodersSize(&n, &size);
    if (!size) return false;
    std::vector<uint8_t> b(size);
    auto* c = reinterpret_cast<ImageCodecInfo*>(b.data());
    GetImageEncoders(n, size, c);
    for (UINT i = 0; i < n; ++i) if (!wcscmp(c[i].MimeType, mime)) { *id = c[i].Clsid; return true; }
    return false;
}
struct Picture {
    Bitmap b;
    Graphics* g;
    Picture(int w, int h, const std::wstring& ground) : b(w, h, PixelFormat32bppARGB), g(new Graphics(&b)) {
        g->Clear(Color(255, 60, 70, 80));
        Bitmap bg(ground.c_str());
        g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g->SetPixelOffsetMode(PixelOffsetModeHalf);
        if (bg.GetLastStatus() == Ok && bg.GetWidth() > 0) g->DrawImage(&bg, Rect(0, 0, w, h), 0, 0, bg.GetWidth(), bg.GetHeight(), UnitPixel);
        g->SetSmoothingMode(SmoothingModeAntiAlias);
        g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    ~Picture() { delete g; }
    void over(uint32_t* px) {                       // premultiplied, as large as the picture
        Bitmap o(b.GetWidth(), b.GetHeight(), int(b.GetWidth()) * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(px));
        g->DrawImage(&o, Rect(0, 0, b.GetWidth(), b.GetHeight()), 0, 0, b.GetWidth(), b.GetHeight(), UnitPixel);
    }
    void save(const std::wstring& path) {
        CLSID id;
        const bool png = path.size() > 4 && path.substr(path.size() - 4) == L".png";
        if (!encoder(png ? L"image/png" : L"image/jpeg", &id)) return;
        EncoderParameters q;
        ULONG v = 92;
        q.Count = 1; q.Parameter[0].Guid = EncoderQuality; q.Parameter[0].Type = EncoderParameterValueTypeLong; q.Parameter[0].NumberOfValues = 1; q.Parameter[0].Value = &v;
        if (b.Save(path.c_str(), &id, png ? nullptr : &q) != Ok) wprintf(L"not written: %ls\n", path.c_str());
    }
};
// Where the minimap stands ([minimap] size 0.22, bottom left): only its place matters here.
inline void minimap(Graphics& g, int w, int h) {
    (void)w;
    const float d = h * .22f, x = h * .025f, y = h - d - h * .025f;
    SolidBrush b(Color(200, 16, 27, 36));
    Pen p(Color(190, 200, 190, 160), h / 540.f);
    g.FillEllipse(&b, x, y, d, d);
    g.DrawEllipse(&p, x, y, d, d);
}
}  // namespace uiio
