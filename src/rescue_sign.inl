namespace stationSign {
// Flush to the weatherboards of the south jamb. Local +z faces the sea.
kit::Mat signFrame() {
    constexpr float c=.98768834f,s=.15643447f;
    return {{{s,0,c},{0,-1,0},{c,0,-s}},
        {(345.195f-180)*1024+434*(.06f*c-3.81f*s),2560-434*1.65f,
         (124.65f+488)*1024-434*(.06f*s+3.81f*c)}};
}
void stationBoard(HookPass& pass,const kit::Mat& sign) {
    pass.display();
    pass.piece(hook_model::Station,sign);
    int n=(std::max)(0,rescue::board.load());
    for (float x:{269.f,216.f,182.f}) {
        pass.piece(hook_model::Part(hook_model::Digit+n%10),sign*kit::move({x,-17,0}));
        n/=10;
    }
}
}
