// Instanced in year_gl. All fittings are in city units. A chair faces +z.
enum Model { Sling, Screen, Rug, Brolly, Pail, Spade, Picnic, Shoe, Radio, Flask, Roll, Scoop,
             Fort, Wicket, Bat, Gull, Wing, Folded, Theatre, Bag, Paper, Bow, Saddle, Keep, Mounds, Count };
int model[Count], print[9];
int donkey=-1;
constexpr uint32_t ivory=0xF1E8D2, ash=0xB58959, red=0xB64135, navy=0x294B68;
Mesh article(Model what) {
    Mesh m;
    const Paint wood{ash,.76f}, metal{0xACAC9E,.4f,.7f}, linen{0xFFFFFF,.92f,0,PAPER};
    auto oval=[&](V3 at,V3 r,uint32_t col) {
        m.put(move(at)*scale(r.x,r.y,r.z)).with({col,.7f})
            .lathe({{0,-1},{.76f,-.68f},{1,0},{.81f,.63f},{0,1}},9);
        m.put({});
    };
    if (what==Sling) {
        for (float x:{-133.f,133.f}) {
            m.with(wood).tube({{x,-8,202},{x,189,-14},{x,484,-159}},9,5);
            m.tube({{x*.92f,-9,-220},{x*.92f,191,135}},9,5);
            m.tube({{x,248,-42},{x,4,-239}},8,5);
            m.with(metal).tube({{x*.86f,131,23},{x*1.09f,131,23}},7,6);
        }
        m.with(wood).tube({{-139,484,-159},{139,484,-159}},10,7)
            .tube({{-129,191,135},{129,191,135}},9,7).tube({{-129,12,-214},{129,12,-214}},8,6);
        // The pad is at y 164 under the ischia, with 42 units to the hip joints.
        V3 seam[]={{0,489,-157},{0,351,-100},{0,229,-68},{0,175,-44},{0,164,0},{0,170,83},{0,195,139}};
        for (int k=0;k<6;++k) {
            V3 a=seam[k], b=seam[k+1], h{111,0,0};
            m.with(linen).quad(b-h,b+h,a+h,a-h,0,float(k)/6,1,float(k+1)/6);
        }
    } else if (what==Folded) {
        for (float x:{-122.f,122.f}) m.with(wood).box({x-8,0,-12},{x+8,570,12});
        for (float y:{26.f,540.f}) m.tube({{-129,y,0},{129,y,0}},9,6);
        for (float x:{-111.f,111.f}) {
            m.with(wood).tube({{x,23,-32},{x,389,14},{x,478,7}},10,5)
                .tube({{x,112,-21},{x,335,24}},8,5);
            m.with(metal).tube({{x*.93f,287,1},{x*1.22f,287,1}},7,6);
        }
        m.with(wood).tube({{-113,121,-21},{113,121,-21}},9,5);
        for (int i=0;i<7;i++) {
            auto sag=[](float y,float x) {return V3{x,32+y*508,-25*std::sin(kPi*y)};};
            float a=i/7.f,b=(i+1)/7.f;
            m.with(linen).quad(sag(a,-95),sag(a,95),sag(b,95),sag(b,-95),0,a,1,b);
        }
    } else if (what==Screen) {
        for (int j=0;j<=4;++j) {
            float x=float(j-2)*375, z=j%2 ? -59.f : 27.f;
            m.with(wood).tube({{x,-62,z},{x,586+float(j%3)*11,z}},8,7);
            if (j==4) break;
            auto fold=[&](int i,float y){
                float a=float(i)/8;
                return V3{x+375*a,y-19*std::sin(kPi*a),z+(j%2 ? 86 : -86)*a-24*std::sin(kPi*a)};
            };
            for (int i=0;i<8;i++)
                m.with(linen).quad(fold(i,-14),fold(i+1,-14),fold(i+1,463),fold(i,463),float(i)/8,0,float(i+1)/8,1);
        }
    } else if (what==Rug) {
        for (int j=0;j<8;++j) for (int i=0;i<6;++i) {
            auto hem=[](int x,int z){return V3{float(x-3)*105,8+2*std::sin(float(3*x+5*z)),float(z-4)*100};};
            m.with(linen).quad(hem(i,j+1),hem(i+1,j+1),hem(i+1,j),hem(i,j),float(i)/6,float(j)/8,float(i+1)/6,float(j+1)/8);
        }
        for(int i=-15;i<=15;++i) for (float z:{-400.f,400.f})
            m.with({ivory}).quad({float(i*20),7,z},{float(i*20+7),7,z},{float(i*20+6),4,z*1.043f},{float(i*20-2),4,z*1.043f});
    } else if (what==Brolly) {
        m.with(metal).tube({{0,-90,0},{0,915,0}},7,8);
        m.with({ivory}).lathe({{14,416},{14,490},{10,495}},8);
        for(int i=0;i<12;++i) {
            auto rib=[&](float x,float y,float r){return ry((float(i)+x)*kPi/6)({0,y,r});};
            m.with({i%2 ? ivory : 0xFFFFFFu,.84f,0,CLOTH})
                .quad(rib(0,835,215),rib(1,835,215),rib(1,901,6),rib(0,901,6))
                .quad(rib(0,740,415),rib(1,740,415),rib(1,835,215),rib(0,835,215));
            for (int j=0;j<4;j++) {
                float a=float(j)*.25f,b=a+.25f;
                auto flap=[&](float h){return rib(h,717-34*std::sin(h*kPi),417);};
                m.quad(flap(a),flap(b),rib(b,740,415),rib(a,740,415));
            }
            m.with(metal).tube({{0,725,0},rib(0,829,215),rib(0,736,415)},3,4);
        }
        m.with({ivory}).lathe({{9,898},{12,909},{7,929},{0,930}},9);
    } else if (what==Pail) {
        m.with({0xFFFFFF,.36f}).lathe({{0,1},{37,1},{51,91},{55,92},{55,97},{48,98},{34,6},{0,6}},14);
        m.with({ivory}).tube({{-51,79,0},{-51,113,0},{-31,144,0},{31,144,0},{51,113,0},{51,79,0}},3,6);
    } else if (what==Spade) {
        m.with({0xFFFFFF}).box({-27,-95,-5},{27,-24,6});
        m.with(wood).tube({{0,-31,0},{0,111,0}},7);
        m.with({red}).tube({{0,108,0},{-22,140,0},{22,140,0},{0,108,0}},6,5);
    } else if (what==Picnic) {
        m.with({0xFFFFFF,.38f}).round({-104,0,-67},{104,132,67},11);
        m.with({ivory}).round({-108,129,-71},{108,159,71},9)
            .tube({{-108,105,0},{-110,185,0},{110,185,0},{108,105,0}},6,6);
        m.with(metal).box({-14,115,67},{14,145,74});
    } else if (what==Shoe) {
        m.with({ivory}).round({-21,0,-55},{21,12,55},5,1);
        m.with({0xFFFFFF}).round({-21,9,-14},{21,32,45},9,1);
        for (float z:{-7.f,3.f,13.f}) m.with({ivory}).box({-14,31,z},{14,33,z+3});
    } else if (what==Radio) {
        m.with({0x403832}).round({-64,0,-23},{64,80,23},5,1);
        m.with(metal).tube({{55,65,-19},{107,276,-19}},1.5f,4).sheet(-56,55,55,70,24);
        for(int i=0;i<7;++i) m.with({0x16191B}).box({-56,7+6.f*i,23},{18,10+6.f*i,26});
        oval({37,33,23},{14,14,6},0xDDD8CA);
    } else if (what==Flask) {
        m.with({red}).lathe({{0,0},{19,0},{21,106},{15,110},{0,110}},10);
        m.with({ivory}).lathe({{21,99},{21,134},{0,134}},10);
        m.with(metal).lathe({{22,96},{22,103}},10);
    } else if (what==Roll) {
        m.with(wood).tube({{0,0,-313},{0,0,313}},15,6);
        for(int j=-5;j<=5;j++) m.with({j%2 ? ivory : navy}).tube({{0,0,float(j*50-25)},{0,0,float(j*50+25)}},35,8);
        m.with({0x835331}).tube({{0,5,-85},{0,62,-20},{0,62,20},{0,5,85}},5,5);
    } else if (what==Scoop) {
        m.with({0xBD864C}).lathe({{1,-98},{23,-4},{0,0}},9);
        oval({0,7,0},{27,26,27},0xFFF1D1);
    } else if (what==Keep || what==Mounds || what==Fort) {
        // sand_damp averages 134,111,85. Darken freshly turned edges.
        int style=what==Keep ? 1 : what==Fort ? 2 : 0;
        auto bank=[&](int i,int ring) {
            float a=(i%27)*(2*kPi/27), b=a*3+style;
            float noise=std::sin(b)+.53f*std::sin(7*a+1.8f)+.4f*std::cos(13*a);
            constexpr float r[]={3,145,208,240,269,284,313}, h[]={71,47,24,6,7,23,-23};
            float radius=r[ring]*(1+.058f*noise);
            return V3{radius*std::sin(a),h[ring]+(ring==5 ? 13 : ring==1 ? 6 : 2)*noise,radius*.92f*std::cos(a)};
        };
        constexpr uint32_t colours[]={0x927857,0x896E51,0x725638,0x5E4935,0x775F49,0x886C4D};
        for (int i=0;i<27;i++) for (int r=0;r<6;r++)
            m.with({colours[r],r==3 ? .4f : .94f}).quad(bank(i,r),bank(i,r+1),bank(i+1,r+1),bank(i+1,r));
        for(int j=0;j<3+style;j++) {
            float a=j*1.58f+.41f*style;
            float h=j==0 ? 1.01f+style*.11f : .52f+.075f*((j*5+style)%4);
            float w=j==0 ? 1.f : .64f;
            Mat root=move(j==0 ? V3{-12,41,5} : V3{145*std::sin(a),25,144*std::cos(a)})*scale(w,h,w);
            m.put(root).with({j%2 ? 0x876E52u : 0x907659u,.96f})
                .lathe({{99,-12},{74,142},{71,150},{61,154},{53,142},{0,142}},14);
            for(int i=0;i<7;i++) {
                m.put(root*ry(i*(2*kPi/7)));
                if (style || j==0) m.box({-14,141,42},{14,171.f+(i*7%11),69});
                else m.put(m.at*move({0,0,51})).lathe({{24,142},{16,168},{5,188},{0,199}},6);
            }
        }
        m.put({});
        for(int i=0;i<8;i++) oval(bank(i+6,5),{float(30+i%4*9),float(19+i*4%23),37},i%2 ? 0x816647 : 0x907251);
        for(int j=0;j<3;j++) oval(bank(16+j*2,1)+V3{0,6,0},{14,7,10},j==1 ? 0xDED2AD : ivory);
        m.with(wood).tube({{-12,173,5},{13,367,5}},4,5);
        m.with({style==1 ? navy : red}).quad({5,310,5},{111,340,8},{112,342,8},{12,365,5});
    } else if (what==Wicket) {
        for(float x:{-42.f,0.f,42.f}) m.with(wood).tube({{x,-25,0},{x,352,0}},7,6);
        m.tube({{-48,356,0},{48,356,0}},5,5);
    } else if (what==Bat) {
        m.with({0xDABB85}).round({-25,-285,-10},{25,-32,10},8,1);
        m.with({navy}).tube({{0,-46,0},{0,56,0}},8);
    } else if (what==Bag) {
        m.with({0x663B24}).round({-61,-95,-24},{61,-10,24},8,1);
        m.with({0xA36543}).box({-61,-52,24},{61,-11,30});
        m.with({0xC7A055,.4f,.5f}).box({-8,-59,30},{8,-40,35});
        m.with({0x552D1A}).tube({{-42,-16,0},{-21,9,0},{21,9,0},{42,-16,0}},4,5);
    } else if (what==Paper) {
        for(int i=0;i<12;i++) {
            float a=i/12.f,b=(i+1)/12.f;
            auto fold=[](float x,float z) {return V3{(x-.5f)*202,18-58*std::abs(x-.5f),z};};
            m.with(linen).quad(fold(a,112),fold(b,112),fold(b,-112),fold(a,-112),a,1,b,0);
        }
    } else if (what==Bow) {
        for(float x:{-1.f,1.f}) m.with({0xFFFFFF}).quad({0,-4,0},{32*x,-17,2},{30*x,17,3},{0,4,0});
    } else if (what==Saddle) {
        const Paint leather{0x563725,.67f}, brass{0xE9AC56,.31f,.75f};
        auto over=[](float a,float z){return V3{118*std::sin(a),369+134*std::cos(a),z};};
        for(int i=-9;i<9;++i) {
            float a=i*.2f,b=a+.2f;
            m.with({0xFFFFFF,.9f,0,CLOTH}).quad(over(a,-172),over(a,66),over(b,66),over(b,-172));
            for(float z:{-172.f,65.f}) m.with({ivory}).tube({over(a,z),over(b,z)},4,4);
        }
        m.with(leather).round({-82,490,-148},{82,514,54},10).round({-85,495,-148},{85,546,-116},14)
            .round({-72,495,31},{72,547,54},8);
        m.tube({{0,534,39},{0,562,53}},9);
        for(float sign:{-1.f,1.f}) {
            float x=sign*119;
            m.with(leather).tube({{0,273,0},{x,328,0},{x,400,0},{x*.64f,500,0}},8,6)
                .tube({{x*.67f,501,-38},{x,395,-38},{x,280,-38}},5,5)
                .tube({{sign*42,617,242},{sign*59,572,260},{sign*52,496,342},{0,461,317}},5,5);
            m.with(brass).tube({{x,280,-38},{x,238,-55},{x,237,-12},{x,280,-38}},4,5);
            m.with({0xFFFFFF}).tube({{0,606,310},{sign*56,600,282},{sign*45,590,218}},6,6)
                .tube({{0,512,393},{sign*45,491,359},{0,453,334}},6,6);
            oval({sign*55,580,279},{6,10,10},0x261F1B);
            oval({sign*58,599,280},{6,7,7},0xDCAF62);
            oval({sign*40,557,304},{10,10,9},0x211B17);
            oval({sign*26,468,400},{6,6,5},0x433732);
        }
        for (int i=0;i<18;++i) {
            V3 root=lerp({0,499,81},{0,604,211},float(i)/17);
            m.with({0x433932}).tube({root,root+V3{0,45,-7}},12,5);
        }
        m.with({0x544137}).tube({{0,432,-278},{0,379,-334},{9,263,-346},{19,149,-356}},9,6);
        oval({20,145,-356},{16,62,16},0x40352B);
    } else if (what==Theatre) {
        for (int side=0;side<4;side++) {
            m.put(ry(kPi*.5f*side));
            for(int j=0;j<13;j++) {
                float x=50.f*j-325;
                m.with({j%2 ? ivory : red,.8f,0,CLOTH}).sheet(x,-30,x+50,side ? 1100.f : 671.f,321);
            }
            m.with({navy}).box({-325,1056,310},{325,1142,332});
            m.with({0xD7AC51}).box({-325,1068,332},{325,1077,338});
        }
        m.put({}).with({navy}).box({-325,642,305},{325,682,371}).sheet(-301,671,301,1066,-223);
        for (float x:{-303.f,303.f}) m.with(wood).tube({{x,-54,324},{x,1178,324}},16);
        m.with({red}).box({-329,1142,-329},{329,1162,329});
    } else if (what==Gull) {
        for (float x:{-19.f,19.f}) m.with({0xC38F75}).tube({{x,56,-8},{x,5,-4},{x,3,26}},4,4);
        oval({0,78,0},{49,53,103},0xF6F4EA);
        oval({0,99,-28},{53,39,104},0xA0AAB4);
        oval({0,129,68},{37,50,39},0xFCFAF4);
        oval({0,155,83},{33,31,36},0xF9FAF3);
        for (float x:{-30.f,30.f}) oval({x,159,92},{5,5,6},0x201F18);
        m.with({0xD99B29}).tube({{0,149,104},{0,149,141},{0,144,148}},8,5);
        m.with({0xAC3823}).box({-6,139,132},{6,143,140});
        m.with({0x303239}).quad({-41,112,-64},{41,112,-64},{23,108,-157},{-23,108,-157});
    } else if (what==Wing) {
        m.with({0xACB7C2}).quad({0,0,42},{148,36,41},{181,22,-47},{0,0,-63})
            .quad({148,36,41},{241,7,-18},{217,4,-69},{181,22,-47});
        m.with({0x393F4A}).quad({241,7,-18},{294,-7,-71},{281,-9,-96},{217,4,-69});
        m.with({ivory}).quad({274,-5,-53},{294,-7,-71},{281,-9,-96},{268,-6,-89});
    }
    return m;
}
beach::Stops stops;
void loadStops() {
    // The promenade's PRMD fixture record, optional in older cities.
    struct Fixture { float x,y,z,angle; uint32_t kind,number,mesh,other; };
    size_t bytes=0;
    const auto* data=static_cast<const uint8_t*>(city::section("PRMD",bytes));
    stops={};
    for(size_t i=0;data && i+sizeof(Fixture)<=bytes;i+=sizeof(Fixture)) {
        Fixture f;
        std::memcpy(&f,data+i,sizeof f);
        UV p{f.x/B,f.z/B},out{std::sin(f.angle),-std::cos(f.angle)};
        if(f.kind==5) stops.counter=p+out*(1.82f*K);
        if(f.kind==11) stops.loo=p+out*(.57f*K);
    }
}
void open() {
    loadStops();
    for(int i=0;i<Count;++i) model[i]=yeargl::add(article(Model(i)));
    city::ShapeFile file;
    FILE* f=nullptr;
    if (city::shape_file(file)) {
        const auto p=file.path.substr(0,file.path.find_last_of(L"/\\"))+L"\\beach.cloth";
        if (_wfopen_s(&f,p.c_str(),L"rb")) f=nullptr;
    }
    std::vector<uint32_t> pixels(512*512);
    for(int i=0;i<9;++i) {
        if (!f || fread(pixels.data(),4,pixels.size(),f)!=pixels.size()) {
            uint32_t dyes[]={0x2B5876,0xB34934,0x498476,0xC09444,0x933F35,0x2F657B,0x5685B8,0xBB4D30,0x888888};
            for(int y=0;y<512;++y) for(int x=0;x<512;++x) {
                uint32_t c=(y/64)%2 ? dyes[i] : ivory;
                if (i>=4 && (x/47)%2) c=(x%47<4 ? ivory : navy);
                pixels[y*512+x]=0xFF000000u|(c&255)<<16|(c&65280)|(c>>16);
            }
        }
        print[i]=yeargl::picture(512,512,pixels.data());
    }
    donkey=-1;
    if (f) {
        unsigned n=0,count=0;
        if (fread(&n,4,1,f) && fread(&count,4,1,f) && n>0 && n<50000 && count && count<=n*8 && !(count%3)) {
            Mesh m;
            m.v.reserve(n);
            for (unsigned i=0;i<n;++i) {
                float a[9];
                if (fread(a,4,9,f)!=9) break;
                uint32_t colour=(unsigned(a[6])<<16)|(unsigned(a[7])<<8)|unsigned(a[8]);
                m.with({colour,.93f}).vertex({a[0],a[1],a[2]},{a[3],a[4],a[5]});
            }
            m.i.resize(count);
            if (m.v.size()==n && fread(m.i.data(),4,count,f)==count &&
                *std::max_element(m.i.begin(),m.i.end())<n) donkey=yeargl::add(m);
        }
        fclose(f);
    }
}
