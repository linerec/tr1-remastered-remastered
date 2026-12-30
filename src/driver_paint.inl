// Optional for older towns. See cars_signs.pictures. One upload at open,
// one sampler on the normal materials pass, no change to indirect draws.
GLuint load_fleet() {
    size_t bytes = 0;
    const auto* data = st.file.get<uint8_t>("LIVR", bytes);
    constexpr int layers = 47, levels = 8;
    constexpr GLenum bc3 = 0x8C4F; // COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT
    size_t size = 0;
    for (int i = 0; i < levels; ++i) size += layers * (1024 >> i) * (512 >> i);
    if (!data || size != bytes) return 0;
    GLuint bank = 0;
    gl.CreateTextures(ARRAY2D, 1, &bank);
    gl.TextureStorage3D(bank, levels, bc3, 1024, 512, layers);
    for (int i = 0; i < levels; ++i) {
        int w = 1024 >> i, h = 512 >> i, n = w * h * layers;
        gl.CompressedTextureSubImage3D(bank, i, 0, 0, 0, w, h, layers, bc3, n, data);
        data += n;
    }
    gl.TextureParameteri(bank, 0x2801, 0x2703);
    gl.TextureParameterf(bank, 0x84FE, 4.f);
    for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(bank, e, 0x812F);
    return bank;
}
