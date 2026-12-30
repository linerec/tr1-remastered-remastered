// Inside the Gutter branch in house_draw. The downpipe spills only
// during rain. Two drops per outlet. The splash clock starts at paving.
if (g.her.rain>.08f && span(d)<sq(4600) && mix(q.seed)%5==0) {
    const V3 lip=q.at(-q.wide*.46f,0,126);
    const float bottom=paving(lip), h=lip.y-bottom;
    if (h>60 && h<7900) {
        const float fall=std::sqrt(h/2129.f);
        for (int j=0;j<2;++j) {
            const float cycle=fall+.23f+.63f*(1.f-g.her.rain);
            const float old=std::fmod(float(g.tick%30000)/30+float(q.seed%131)*.071f+j*.5f*cycle,cycle);
            if (old<fall) put(BALL,lip+V3{0,-2129.f*old*old,0},scale(2.4f,3+9*old,2.4f),0xBEDFE8);
            else if (old<fall+.16f) {
                float r=9+295*(old-fall);
                for (int k=0;k<5;++k) put(BALL,{lip.x+r*std::cos(k*1.257f),bottom+3+13*std::sin((old-fall)*19.6f),
                    lip.z+r*std::sin(k*1.257f)},scale(2,4,2),0xACC7CB);
            }
        }
    }
}
