// Inside cityTalk. An answer that ends the conversation goes out with him
// as a street line, even if the companion is still writing.
bool action(brawl::Choice k) {
    if (k==brawl::Insult || k==brawl::Threat || k==brawl::Mock) {
        const uint32_t c=s.who.citizen;
        bool rough;
        {
            brawl::Spoken one(c);
            rough=will::affront(c,k==brawl::Threat?fight::Threatened:k==brawl::Mock?fight::Mocked:fight::Insulted);
        }
        if (rough) {
            talk.side=0; talk.typed=false; talk.rows.clear(); talk.row=0;
            rough_turn(brawl::label(k,false),k==brawl::Threat);
            return true;
        }
    }
    const auto* reply=brawl::offer(s.who.citizen,k,korean());
    if (!reply) return false;
    clear(); face={};
    talk.side=0; talk.lit=-1; talk.typed=false; talk.rows.clear(); talk.row=0;
    talk.line=reply; talk.fresh=true; s.talked=s.who.citizen;
    if (brawl::leaves(s.who.citizen)) {
        talk.last=reply;
        if (grounded && k>=brawl::Shake && k<=brawl::Cheek) ground::end(common,ground::Answered);
    }
    else {
        if (lively.on) {
            lively.table=L"She: "+std::wstring(brawl::label(k,false))+L" You: "+reply;
            lively.done=true; lively.waits=false; lively.tabled=true;
        }
        say(s.who.citizen,reply);
    }
    return true;
}
void actions(std::vector<Row>& r,bool ko) {
    if (!brawl::adult(s.who.citizen)) return;
    if (!talk.side) {
        if (r.size()+2<=Panel::mostChoices) {
            r.push_back({Side,1,ko?L"\ub2e4\uc815\ud558\uac8c\u2026":L"Friendly\u2026"});
            r.push_back({Side,2,ko?L"\ubb34\ub840\ud558\uac8c\u2026":L"Rude\u2026"});
        }
        return;
    }
    const auto add=[&](brawl::Choice k){ r.push_back({Gesture,int(k),brawl::label(k,ko)}); };
    if (talk.side==1) {
        for (auto k:{brawl::Kind,brawl::Shake,brawl::Arm,brawl::Hug,brawl::Hand,brawl::Cheek,brawl::Apology}) add(k);
    } else for (auto k:{brawl::Insult,brawl::Threat,brawl::Push,brawl::Slap}) add(k);
    r.push_back({Side,0,brawl::label(brawl::Nothing,ko)});
}
bool manner_of_speech(const std::wstring& text,int chosen) {
    if (!talk.on || !grounded || !brawl::adult(s.who.citizen)) return false;
    const auto k=brawl::words(text.c_str());
    // Keep apologies, thanks for directions and answers to his requests in
    // the original exchange. Let the model interpret her own words if present.
    if (chosen>=0 && chosen<fills) {
        const auto m=choices[chosen].move;
        if (m==ground::Apologise) brawl::offer(s.who.citizen,brawl::Apology,korean());
        else if (m==ground::Thank || m==ground::Encourage || m==ground::Praise) brawl::offer(s.who.citizen,brawl::Kind,korean());
        else if (m==ground::Order || m==ground::Complain) return action(brawl::Mock);
        else if (k==brawl::Insult || k==brawl::Threat) return action(k);
        return false;
    }
    if (k==brawl::Nothing || (lively.on && able)) return false;
    if (k==brawl::Apology || (k==brawl::Kind && *common.here.purpose)) { brawl::offer(s.who.citizen,k,korean()); return false; }
    return action(k);
}
