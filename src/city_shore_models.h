// Part of city_rooms_gl.cpp. Use the existing selector for loose props.
// No extra draw, and nothing in the baked room or its paint is changed.
float liquid_part(const char* name) {
    if (!strncmp(name,"ck_drop",16) || !strncmp(name,"ck_crown",16)) return .11f;
    if (!strncmp(name,"ck_ripple",16)) return .12f;
    if (!strncmp(name,"water",16) || !strncmp(name,"cs_water",16)) return .13f;
    return 0.f;
}
