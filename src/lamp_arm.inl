// Work on DrawLara's sample, not the collision skeleton. The second game
// packs its flare poses differently: retain the actual arm while it holds one.
void pose(uint8_t* it){
    if(!it || it!=game::lara_item())return;
    const bool flare=eng::two() && read<int16_t>(game::lara_info(),game::INFO_GUN_TYPE)==::tr2::GUN_FLARE;
    const bool electric=torch::carried>=0; // JOY torch
    if(!electric && !flare && (!s.active || !s.ready))return;
    posture::Joint j[15];
    if(!posture::read(it,j))return;
    const auto belt=j[0].p-j[0].r.x*163-j[0].r.z*22-j[0].r.y*38;
    s.hip={belt.x,belt.y,belt.z};
    auto* a=j+11;
    auto chest=j[7].r;
    if(flare && !read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS)){
        auto arm=chest.inv()*(a[2].p-a[0].p);
        float span=norm(a[1].p-a[0].p)+norm(a[2].p-a[1].p);
        if(span>50 && arm.z>span*.42f && arm.y<span*.45f)s.native=arm*(1/span);
    }
    // JOY torch. Use the same flare sample and shoulder limits. While
    // swimming or using the hand for something else it stays on her strap.
    if(electric){
        bool free=!strip::hands && !flare /* JOY strip */ && !s.active && s.ready && !s.reach && !hook::busy() && !hook::link().selected &&
            !read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS) && !posture::holds(read<int16_t>(it,game::ITEM_STATE));
        if(free && solve(a,chest,1.f,s.native)){
            posture::write(it,j);
            const auto hand=a[2].p+a[2].r.y*27;
            const auto place=position(it);
            std::lock_guard<std::mutex> lock(torch::gate);
            auto& g=torch::grip;
            g.held=true;
            g.hand[0]=hand.x;g.hand[1]=hand.y;g.hand[2]=hand.z;
            g.at[0]=place.x+hand.x;g.at[1]=place.y+hand.y;g.at[2]=place.z+hand.z;
        }else{
            std::lock_guard<std::mutex> lock(torch::gate);
            torch::grip.held=false;
        }
    }
    if(!s.active || !s.ready)return;
    if((s.blend>0 || s.carry>0) && !flare){
        // Hanging it is held a little off her thigh, whatever that arm would do in a run; raised, as she raises a flare.
        const float span=norm(a[1].p-a[0].p)+norm(a[2].p-a[1].p);
        const street::V high=norm(s.native)>.2f?s.native:street::V{-58/(std::max)(span,1.f),-.34f,.73f},low{-.27f,.90f,.13f};
        if(solve(a,chest,(std::max)(s.blend,.88f*s.carry),high*s.blend+low*(1-s.blend)))posture::write(it,j);
    }
    auto palm=a[2].p+a[2].r.y*27;
    s.palm={palm.x,palm.y,palm.z};
    s.hand=s.blend>0 || s.carry>0;
    // Use this very sample for the picture, even if the render and control
    // clocks differ. The dynamics use the previous measured pivot next tick.
    auto m=hang(position(it));
    std::lock_guard<std::mutex> guard(link().lock);
    picture().lamp=m;
}
