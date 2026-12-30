// Reserve ten trades for vans out on rounds. No parked stock uses
// these numbers. Allocate once at birth, never change a visible vehicle.
void Traffic::letter(Car& c, float hour, uint8_t zone, float x, float z) {
    const bool home = zone == Terrace || zone == Georgian || zone == Estate || zone == Suburb || zone == Village;
    const bool market = hypotf(x - 202 * kBlock, z - 295 * kBlock) < 63 * kBlock ||
                        hypotf(x - 340 * kBlock, z - 150 * kBlock) < 48 * kBlock;
    const bool trade = market || zone == Port || zone == Wharf || zone == WorksQ || zone == Docklands;
    const uint32_t h = mix(c.seed + 173);
    auto apply = [&](unsigned number) { c.tint = (c.tint & 0xffffffu) | ((128u + number) << 24); };
    if (c.kind == Cab) {
        apply(h % 10 < 8 ? 41 : h % 10 == 8 ? 39 : 40);
        return;
    }
    if (c.kind != Van && c.kind != Lorry && c.kind != BusK) return;
    if (c.kind == BusK && (c.seed & 32u)) return;
    uint64_t used = 0;
    int vans = 0, signed_vans = 0;
    for (const auto& other : cars_) {
        if (other.doing == Nothing) continue;
        if (other.tint >> 24 == 143u || other.tint >> 24 == 156u) used |= (1ull << 15) | (1ull << 28);
        if (other.kind != c.kind) continue;
        unsigned id = other.tint >> 24;
        if (id > 128 && id <= 169) used |= 1ull << (id - 128);
        ++vans;
        signed_vans += id > 128;
    }
    const auto free_ = [&](unsigned number) { return !(used & (1ull << number)); };
    if (c.kind == BusK) {
        for (unsigned i = 0; i < 10; ++i) {
            unsigned n = 29 + (h % 10 + i) % 10;
            if (free_(n)) { apply(n); return; }
        }
        apply(29 + h % 10);
    } else if (c.kind == Lorry) {
        // A seven-and-a-half ton collection body on the morning round.
        if (home && hour >= 6 && hour < 11 && free_(28)) {
            c.seed &= ~96u;
            apply(28);
        } else if (trade) {
            unsigned n = 23 + 2 * (h & 1u);
            if (!free_(n)) n = 48 - n;
            if (free_(n)) { c.seed &= ~96u; apply(n); }
            else c.seed = (c.seed & ~96u) | (32u << (h & 1u));
        } else c.seed = (c.seed & ~96u) | (32u << (h & 1u));
    } else if (signed_vans < (3 * (vans + 1) + 2) / 5) {
        // Plumbing, paper, laundry, glass, electrics, windows, telephone,
        // flowers, upholstery, parks. The first preference follows the district.
        static constexpr unsigned route[] = {1, 5, 7, 8, 9, 13, 16, 18, 20, 15};
        unsigned start = market ? (h % 2 ? 1 : 7) : trade ? (h % 2 ? 3 : 4) : (hour < 11 ? h % 9 : h % 10);
        unsigned count = hour < 11 ? 9u : 10u;  // keep the council's morning refuse round unique
        for (unsigned i = 0; i < count; ++i) {
            unsigned n = route[(start + i) % count];
            if (free_(n)) { apply(n); return; }
        }
    }
}
