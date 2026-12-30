// LFHT contains only the pedestrian deck strips. Do not lift the town onto roofs in PLAT.
if (decks.n && x > 320*kBlock && z < 102*kBlock && z > 65*kBlock) {
    for (const auto& p : decks) {
        const float dx=p.b[0]-p.a[0], dz=p.b[2]-p.a[2], rx=x-p.a[0], rz=z-p.a[2], l=dx*dx+dz*dz;
        const float dot=rx*dx+rz*dz, side=rx*dz-rz*dx;
        if (l==0 && rx*rx+rz*rz<=p.half*p.half) return p.a[1];
        if (l>0 && dot>=0 && dot<=l && side*side<=l*p.half*p.half) return p.a[1]+(p.b[1]-p.a[1])*(dot/l);
    }
}
