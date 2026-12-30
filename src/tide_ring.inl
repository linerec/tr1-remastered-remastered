// JOY tide. The wheel keeps its own pause and mouse capture while
// reading. Print on opening, turning a leaf or changing the window.
int leaf=-1, printedLeaf=-1;
bool reading(bool down) {
    g_tick_ms=GetTickCount64();
    const auto key=[](int vk) { return (GetAsyncKeyState(vk)&0x8000)!=0; };
    if (down || key(VK_ESCAPE) || key('E') || g_pad.hit(keys::PadB) || g_pad.hit(keys::PadA)) {
        leaf=-1; g_key_prev=down; g_closed_ms=g_tick_ms;
        InterlockedExchange(&g_closed_new,1);
        keys::taken();
        return false;
    }
    const LONG scroll=InterlockedExchange(&g_notches,0);
    static bool held=false;
    const bool left=key(VK_LEFT),right=key(VK_RIGHT);
    const int move=scroll<0 || g_pad.hit(keys::PadR) || (right && !held) ? 1 :
        scroll>0 || g_pad.hit(keys::PadL) || (left && !held) ? -1 : 0;
    held=left || right;
    leaf=(leaf+move+13)%13;
    return true;
}
void show_table(POINT origin,int cw,int ch) {
    const int w=(std::min)(cw,ch*1560/1060), h=w*1060/1560;
    if (w<2 || !tide::paintBook) { g_open=false; hide(); return; }
    if (g_dim || w!=g_cw || h!=g_ch || !g_pix) {
        free_surface();
        if (!make_dib(w,h,&g_mem,&g_bmp,&g_pix)) { g_open=false; hide(); return; }
        g_cw=w; g_ch=h; printedLeaf=-1;
    }
    const POINT pos={origin.x+(cw-w)/2,origin.y+(ch-h)/2};
    if (leaf!=printedLeaf) {
        tide::paintBook(g_pix,w,h,leaf);
        printedLeaf=leaf;
    } else if (pos.x==g_pos_shown.x && pos.y==g_pos_shown.y && g_shown) return;
    present(pos,255);
}
