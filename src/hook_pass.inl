    if (const int room=hook::pictureRoom(); room>=0 && !images::peeking()) {
        const float* light=home ? city::her_light():nullptr;
        float rgb[3]={};
        if (!light || light[3]==0) {
            light=nullptr;
            if (size_t(room)<g_level.fog_rooms.size()) {
                const auto& r=g_level.fog_rooms[room];
                const float brightness=1.f-r.ambient/8192.f;
                rgb[0]=rgb[1]=rgb[2]=.38f+.7f*brightness;
                light=rgb;
            }
        }
        hook::draw(city_pass::gl_proc,g_fx.view,g_cam_proj,home ? home_night::light.night:0.f,light);
    }
