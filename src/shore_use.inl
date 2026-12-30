// The last frame proposes a find. The control thread checks the reach
// again before giving it the key. Only a committed shell leaves the beach.
bool shore_offer(uint8_t* lara,bool act,std::wstring& prompt) {
    auto f=shore::closest();
    if(f.id<0) return false;
    auto pose=street_pose(lara);
    double at_[3];
    city::origin(at_);
    float dx=f.x+float(at_[0])-pose.x,dz=f.z+float(at_[2])-pose.z;
    float metres=std::hypot(dx,dz)/434,off=actkey::off_by(pose.yaw,dx,dz);
    if(metres>1.48f || off>1.94f || std::abs(at_[1]-f.y-pose.y)>390) return false;
    int id=1200000+f.id;
    actkey::claim(actkey::Thing,id,off,metres);
    if(!actkey::mine(actkey::Thing,id)) return false;
    const bool ko=quest_in_korean();
    if(f.id>=20) {
        prompt=ko ? L"\ub3cc\uc774\ub098 \ud574\ucd08 \ub4e4\ucdb0 \ubcf4\uae30" : L"Look underneath";
        if(act) shore::turn(f);
        return true;
    }
    const auto& shell=shore::shells[f.id];
    auto& store=account::store();
    if(store.book.step(shell.id)) return false;
    prompt=std::wstring(ko ? L"\uc870\uac1c \uc90d\uae30   " : L"Pick up   ")+(ko ? shell.ko : shell.en);
    if(act) {
        auto next=store.book;
        if(next.things.size()>=account::MaxThings) {
            log("flats: no room in account for shell");
            ui_note(ko ? L"\uc18c\uc9c0\ud488\uc5d0 \uc790\ub9ac\uac00 \uc5c6\uc2b5\ub2c8\ub2e4." : L"No room in your collection.");
        } else {
            next.things.emplace(shell.id,1);
            if(store.commit(std::move(next))) {
                shore::collection(store.book);
                ui_note(std::wstring(ko ? L"\uc870\uac1c \uc218\uc9d1   " : L"Shell collection   ")+(ko ? shell.ko : shell.en));
            } else account::trouble();
        }
    }
    return true;
}
