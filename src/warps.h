#pragma once
#include <atomic>

// The places of Kingsmere one can go to at once from the cheats (F11): the ways down first, then the stations, the closed line
// section by section, the town and the way home. warp_game.inl takes her there.
namespace trmod { namespace warps {
enum Kind { Door, Room, Closed, Again, Street, Museum, Sea, Parlour, Quay, Strip, Slip, School };
struct Place {
    const wchar_t* group;           // the heading over it, or null
    const wchar_t* label;
    Kind kind;
    const char* room;               // of the pack; Door: she stands in the street before it
    float x, y, z, yaw;             // metres of the room, degrees, 0 out of its front. Street: blocks of the town's map and the way she looks
    int gates;                      // Closed: so many of its five gates are open behind her. Sea: 4 * the place + the course (sea_tale.h).
                                    // Parlour, Quay: the pieces of "The other half" that lie ready there (venice.h). Quay: y in units. Strip: room = the word for it
                                    // Slip (as Street), School (as Room): the pieces of "Four pulls" (rig.h)
    bool lamp;                      // and she has her ticket and the lamp
};
constexpr int seas = 5;             // these come first; the test word counts from the next
constexpr Place places[] = {
    {L"The thing in the fog, at once", L"From the end of the mole: it walks past", Sea, nullptr, 408.8f,0,180.5f,100, 0,false},
    {nullptr, L"From the lifeboat slip: it has stood there all along", Sea, nullptr, 345.2f,0,119.6f,98, 9,false},
    {nullptr, L"From the far end of the pier: it rises out of the sea", Sea, nullptr, 436.6f,0,80.8f,92, 6,false},
    {nullptr, L"From the last beach steps: it rises out of the sea", Sea, nullptr, 334.6f,0,26.0f,95, 14,false},
    {nullptr, L"From the net lofts: it walks past", Sea, nullptr, 347.0f,0,130.6f,98, 16,false},
    {L"Ways down", L"High Street station, from the street", Door, "ku_h0", 0,0,1.9f,180, 0,false},
    {nullptr, L"Kingsmere Central, from the street", Door, "ku_h1", 0,0,1.9f,180, 0,false},
    {nullptr, L"South Side station, from the street", Door, "ku_h2", 0,0,1.9f,180, 0,false},
    {nullptr, L"Seafront station, from the street", Door, "ku_h3", 0,0,1.9f,180, 0,false},
    {nullptr, L"Ocean Terminal station, from the street", Door, "ku_h4", 0,0,1.9f,180, 0,false},
    {nullptr, L"Docklands station, from the street", Door, "ku_h5", 0,0,1.9f,180, 0,false},
    {L"The underground", L"High Street, the platform", Room, "kd_high", -3.7f,0,-9.6f,180, 0,false},
    {nullptr, L"Kingsmere Central, the great hall", Room, "kd_hall", 0,10.4f,-6.9f,180, 0,false},
    {nullptr, L"Kingsmere Central, the deep platforms", Room, "kd_deep", -14.2f,.1f,-15.6f,90, 0,false},
    {nullptr, L"South Side, the platforms", Room, "kd_south", -1.2f,.1f,-14,180, 0,false},
    {nullptr, L"Seafront, the platforms", Room, "kd_sea", -10.3f,.1f,-16.5f,65, 0,false},
    {nullptr, L"Ocean Terminal, the platforms", Room, "kd_ocean", 0,.6f,-26,0, 0,false},
    {nullptr, L"Docklands, the platforms", Room, "kd_dock", -29,.6f,-25.3f,90, 0,false},
    {L"Between the stations, on foot", L"Kingsmere Central to High Street, the tram bore", Room, "kt_1", 0,-.82f,-14,90, 0,false},
    {nullptr, L"High Street to South Side, Market Bank", Room, "kt_2", 0,-2.82f,-14,90, 0,false},
    {nullptr, L"South Side to Seafront, Battery Road", Room, "kt_3", 0,-.82f,-14,90, 0,false},
    {nullptr, L"Seafront to Ocean Terminal, under the harbour", Room, "kt_4", 0,-.82f,-14,90, 0,false},
    {nullptr, L"Ocean Terminal to Docklands, North Works", Room, "kt_5", 0,-.82f,-14,90, 0,false},
    {L"The closed line", L"The green door at the end of High Street", Room, "kd_high", 27.6f,.1f,-5.7f,57, 0,false},
    {nullptr, L"The walk along the old track", Closed, "kc_walk", -31.06f,0,-8.84f,90, 0,false},
    {nullptr, L"I  Beacon Halt, shut in 1962", Closed, "kc_halt", -5,.1f,-11.5f,90, 0,false},
    {nullptr, L"I  The cable galleries", Closed, "kc_cable", -9.5f,0,-29.2f,-90, 0,false},
    {nullptr, L"II  The carriage shed", Closed, "kc_shed", -12,.1f,-21.6f,90, 1,false},
    {nullptr, L"II  The inspection pits", Closed, "kc_pits", 4,.1f,-17,180, 1,false},
    {nullptr, L"III  The storm drain", Closed, "kc_storm", -26.6f,4.1f,-16.5f,96, 2,false},
    {nullptr, L"The passage without light", Closed, "kc_coats", -26,0,-12.52f,90, 3,false},
    {nullptr, L"The waiting room", Closed, "kc_wait", -8,.1f,-12.9f,118, 3,true},
    {nullptr, L"IV  The bath house", Closed, "kc_bath", 4,2.4f,-14,180, 3,true},
    {nullptr, L"IV  The lift shaft", Closed, "kc_shaft", 0,-6,-25.2f,0, 3,true},
    {nullptr, L"V  The buried river", Closed, "kc_river", -15.2f,.1f,-5.85f,88, 3,true},
    {nullptr, L"V  The lock", Closed, "kc_lock", 12.3f,10.1f,-10.2f,-100, 3,true},
    {nullptr, L"V  The deep shelter", Closed, "kc_shelter", 0,.1f,-6,180, 3,true},
    {nullptr, L"VI  The signal", Closed, "kc_throat", -20.1f,0,-14,90, 5,true},
    {nullptr, L"Begin the closed line again", Again, "kd_high", 27.6f,.1f,-5.7f,57, 0,false},
    {L"The way to Venice", L"The cone theatre in the ice-cream parlour", Parlour, "bassi", -.6f,0,-2.6f,-90, 1,false},
    {nullptr, L"The motor boat, and the gate that shuts", Quay, nullptr, 338.6f,-2365,252.55f,150, 6,false},
    {nullptr, L"Sixteen lamps in the fog", Strip, "strip begin", 0,0,0,0, 16,false},
    {nullptr, L"The aeroplane comes down", Strip, "plane land", 0,0,0,0, 16,false},
    {nullptr, L"Over the town, out of the open door", Strip, "plane stand", 0,0,0,0, 16,false},
    {L"The way to the rig", L"Rockets over the lifeboat slip", Slip, nullptr, 344.05f,0,120.72f,100, 1,false},
    {nullptr, L"The pressure chamber in the old diving school", School, "lowe", -.4f,0,-2.0f,180, 2,false},
    {nullptr, L"Over the drowned ballroom, from the pier head", Slip, nullptr, 436.6f,0,80.8f,92, 4,false},
    {nullptr, L"The ninth night: the sea plane without lights", Slip, nullptr, 352.0f,0,137.4f,115, 8,false},
    {L"The town", L"High Street", Street, nullptr, 202.5f,0,267,352, 0,false},
    {nullptr, L"Market Place", Street, nullptr, 198,0,293,24, 0,false},
    {nullptr, L"The Minster", Street, nullptr, 180,0,268,318, 0,false},
    {nullptr, L"Exchange Square", Street, nullptr, 266,0,339,30, 0,false},
    {nullptr, L"Queen's Park", Street, nullptr, 313,0,396,335, 0,false},
    {nullptr, L"The seafront and the pier", Street, nullptr, 339.5f,0,104.5f,110, 0,false},
    {nullptr, L"The beach, from the head of the steps", Street, nullptr, 328.6f,0,44.0f,90, 0,false},
    {nullptr, L"The rides on the pier", Street, nullptr, 381.f,0,84.3f,80, 0,false},
    {nullptr, L"The big wheel", Street, nullptr, 334.f,0,78.5f,230, 0,false},
    {nullptr, L"The harbour and the Titanic", Street, nullptr, 473.3f,0,185.7f,300, 0,false},
    {nullptr, L"The cable car that never stops", Street, nullptr, 301.42f,0,401.13f,145, 0,false},
    {L"Home", L"The museum: grappling hook and lamp", Museum, nullptr, 0,0,0,0, 0,false},
    {L"Kingsmere beach", L"The eight second switch-on", Street, "dusk", 346.0f,0,62.0f,2, 1,false},
    {nullptr, L"The wheel after dark", Street, "night", 347.0f,0,66.0f,310, 2,false},
    {nullptr, L"The lighthouse through the piles", Street, "beam", 347.0f,0,80.0f,27, 3,false},
    {nullptr, L"The crabber rounds the mole", Street, "dawn", 347.7f,0,142.8f,77, 4,false},
    {nullptr, L"Sunday practice launch", Street, "lifeboat", 344.05f,0,120.72f,29, 5,false},
    {nullptr, L"The wall in a gale", Street, "gale", 330.0f,0,44.0f,88, 6,false},
    {nullptr, L"The first sun across the water", Street, "sunrise", 344.0f,0,36.0f,61, 7,false},
    {nullptr, L"Low water looking west", Street, "mirror", 348.0f,0,60.0f,300, 8,false},
    {nullptr, L"Porpoises off the pier head", Street, "porpoises", 436.9f,0,80.8f,113, 9,false},
    {nullptr, L"The sea sparkle: a night when the waves shine blue", Street, "glow", 350.0f,0,54.0f,90, 10,false},
    {nullptr, L"What lives out there: stand in the sea and look out", Street, "whale", 353.0f,0,54.0f,90, 10,false},
    {nullptr, L"The moon path", Street, "moon", 344.0f,0,39.0f,127, 11,false},
    {nullptr, L"After a shower", Street, "rainbow", 343.0f,0,44.0f,72, 12,false},
    {nullptr, L"Saturday on the pier", Street, "band", 407.8f,0,82.2f,94, 13,false},
    {nullptr, L"Last Saturday in August", Street, "fireworks", 354.0f,0,74.0f,91, 14,false},
    {nullptr, L"The sea behind the huts", Street, "sound", 319.0f,0,44.0f,90, 15,false}
};
constexpr int count = int(sizeof(places)/sizeof(places[0]));
inline std::atomic<bool>& available() { static std::atomic<bool> a{false}; return a; }
inline std::atomic<int>& pending() { static std::atomic<int> p{-1}; return p; }
inline bool request(int index) {
    if (!available() || index<0 || index>=count) return false;
    int empty=-1;
    return pending().compare_exchange_strong(empty,index);
}
} }
