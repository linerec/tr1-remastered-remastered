    // The flat things (flat.h): as bright as the place she stands in, by the same measure as the line thrower (hook_pass.inl).
    if (home && flat::wanted() && !images::peeking()) {
        const float* const town=city::her_light();
        const float night=home_night::light.night;
        float lit[3]={1-.46f*night,1-.40f*night,1-.24f*night};
        if (town && town[3]!=0) for (int i=0;i<3;++i) lit[i]=std::clamp(town[i],.36f,1.15f);
        else if (const uint8_t* const it=tr1::lara_item()) {
            const int room=*reinterpret_cast<const int16_t*>(it+tr1::ITEM_ROOM);
            if (room>=0 && size_t(room)<g_level.fog_rooms.size() && !(g_level.fog_rooms[room].flags&8))
                lit[0]=lit[1]=lit[2]=std::clamp(.38f+.7f*(1.f-g_level.fog_rooms[room].ambient/8192.f),.36f,1.f);
        }
        for (float& c:lit) c*=c;
        flat::draw(city_pass::gl_proc,g_fx.view,g_cam_proj,lit);
    }
