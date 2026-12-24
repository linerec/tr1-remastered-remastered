// The machines as shapes: the telephone box and its telephone, what lies on its shelf, the lodging and what stands on
// its table, the shop window. Built once when the city opens. Units and axes as machine_kit.h.
#pragma once
#include "machine_kit.h"

namespace trmod { namespace model {
enum Id : int {
    BOX,
    BOX_DOOR,
    BOX_INSIDE,
    BOX_SIGN,
    BOX_SIDE_SIGN,
    BOX_LAMP,
    BOX_SHADE,
    NOTICE,
    POSTER,
    ADVERT,
    PHONE,
    PHONE_FACE,
    PHONE_KEY,
    PHONE_DISPLAY,
    PHONE_BUTTON,
    PHONE_FLAP,
    PHONE_HOOK,
    RECEIVER,
    DIRECTORY,
    LEAF,
    COIN,
    COIN_SEVEN,
    CARD,
    CASSETTE,
    REEL,
    PENCIL,
    PAGER,
    PAGER_FACE,
    PAGER_KEY,
    ROOM,
    ROOM_WALLS,
    ROOM_CURTAIN,
    TABLE,
    LAMP_STAND,
    LAMP_SHADE,
    DISH,
    JAR,
    HOUSE_PHONE,
    HOUSE_RECEIVER,
    HOUSE_KEY,
    ANSWER,
    ANSWER_LAMP,
    ANSWER_KEY,
    ANSWER_FIGURE,
    TV,
    VIDEO,
    VIDEO_CLOCK,
    TV_SCREEN,
    REMOTE,
    REMOTE_KEY,
    DECK,
    DECK_KEY,
    DECK_LID,
    DECK_NEEDLE,
    DECK_KNOB,
    DECK_COUNTER,
    FRONT_DOOR,
    BELL_LABEL,
    SHEET,
    SHOP,
    SHOP_GLASS,
    SHOP_SIGN,
    SHOP_PAD,
    SHOP_BACK,
    BIG_TV,
    BIG_SCREEN,
    NAME_PLATE,
    POST,
    CAL_BACK,
    CAL_BLOCK,
    CAL_PAGE,
    ALARM,
    ALARM_FACE,
    kModels
};
kit::Mesh make(Id id);
kit::Mesh leaf(float turned);                              // a page of the directory on its way over, 0..1
kit::Mesh cord(kit::V3 a, kit::V3 da, kit::V3 b, kit::V3 db, float slack, bool steel);
// Where things are on the telephone, from its middle on the wall behind it.
constexpr float kPhoneX = -26, kPhoneY = 690, kPhoneZ = -176, kFace = 44;
constexpr float kShelfY = 540, kShelfZ = -118;
kit::V3 key_place(int i);                                  // 0..11: 1-9 * 0 #
constexpr kit::V3 kHook{-46, 8, 58}, kSlot{52, 45, 46}, kCardSlot{14, -33, 47}, kEject{53, 12, 46}, kLoud{53, -9, 46},
    kTray{29, -66, 40};
constexpr kit::V3 kBook{112, 607, -150};                   // the directory's middle, in the box
// On the table of the lodging: the top is y 0.
// On the wall beside the window (room's axes): the calendar's nail. On the table: the clock.
constexpr kit::V3 kCalendar{492, 742, -619};
constexpr kit::V3 kAlarm{292, 0, 122};
constexpr kit::V3 kTv{-235, 0, -95}, kDeck{95, 0, -70}, kAnswer{-62, 0, 60}, kHouse{-160, 0, 95}, kDish{255, 0, 60},
    kRemote{-250, 0, 105}, kPagerAt{188, 0, 105};
} }
