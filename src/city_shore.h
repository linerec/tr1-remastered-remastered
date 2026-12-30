// Part of city_gl.cpp. One read when the town opens. No frame buffers
// or per-view copies: the sea borrows this same texture after the town.
GLuint load_shore(const wchar_t* folder) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, (std::wstring(folder)+L"\\shore.bin").c_str(), L"rb") || !f) return 0;
    char tag[8];
    bool ok = fread(tag, 1, 8, f)==8 && !memcmp(tag,"SHORE001",8);
    std::vector<uint32_t> map(2048*2048);
    for (int z=0; ok && z<2048; z+=32) for (int x=0; ok && x<2048; x+=32) {
        uint32_t solid = 0;
        ok = fread(&solid,4,1,f)==1;
        for (int j=0; ok && j<32; ++j) {
            auto* p = map.data()+(z+j)*2048+x;
            if (solid) std::fill_n(p,32,solid);
            else ok = fread(p,4,32,f)==32;
        }
    }
    fclose(f);
    if (!ok) return 0;
#ifdef WITH_RIDES
    boat::shore(map.data()); // JOY boat
#endif
    GLuint id = 0;
    gl.CreateTextures(TEX2D,1,&id);
    gl.TextureStorage2D(id,1,0x8058,2048,2048);
    gl.TextureSubImage2D(id,0,0,0,2048,2048,0x1908,0x1401,map.data());
    for (GLenum e : {0x2801u,0x2800u}) gl.TextureParameteri(id,e,0x2601);
    for (GLenum e : {0x2802u,0x2803u}) gl.TextureParameteri(id,e,0x812F);
    return id;
}
