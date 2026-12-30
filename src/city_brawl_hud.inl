// A custodian helmet, the badge still light when the search goes dim.
void helmets(int width,int height,std::vector<machgl::Sprite>& list) {
    const int rank=brawl::helmets();
    if (!rank) return;
    static int pic=-1;
    if (pic<0) {
        paint::Canvas c(64,64);
        constexpr uint32_t ink=0xFF152337, edge=0xFFF4EEDB;
        c.disc(32,10,9,6,ink);
        c.disc(32,31,22,24,ink);
        c.box(5,42,54,14,ink,7);
        c.disc(32,31,19,21,edge);
        c.box(8,44,48,9,edge,4);
        c.disc(32,11,6,3,edge);
        c.box(12,39,40,4,ink);
        c.shape({32,19,35,25,42,23,39,31,32,38,25,31,22,23,29,25},ink);
        c.disc(32,29,3,3,0xFFFFBF57);
        pic=machgl::picture(64,64,c.rgba().data());
    }
    const float s=(std::max)(15.f,height/42.f);
    const float alpha=rank<0?.65f+.26f*float(std::cos(seconds()*5)):1.f;
    for (int i=0;i<5;++i) list.push_back({pic,width-(6.5f-i)*s,1.55f*s,s,s,i<std::abs(rank)?alpha:.19f});
}
