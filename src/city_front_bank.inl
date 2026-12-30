// People banks made before the pier still serve the old town. Keep the same indices for lent films.
if (ns == size_t(ActFrontChips)*kManners*2) {
    static std::vector<Set> old;
    old.resize(size_t(kActs)*kManners*2);
    std::copy_n(st.sets,ns,old.data());
    size_t pos = ns;
    for (Act fallback : {ActChair,ActHandsOn,ActCountHeads,ActCamera,ActCountHeads,ActWipe,ActLiftCap}) {
        std::copy_n(st.sets+size_t(fallback)*kManners*2,kManners*2,old.data()+pos);
        pos += kManners*2;
    }
    st.sets = old.data();
}
