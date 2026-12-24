// The town plan of 1997: the sheet laras_home/city/townplan.py writes (trr_city\kingsmere.map), painted in tiles by
// threads of its own, its names, the way along its streets. No game, no window: map.cpp puts it on the screen,
// test/map_test.cpp and tools/mapview.cpp look at it. Blocks (1024 units) east and north, as in the level.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace trmap { namespace plan {

// The sorts of shape in the order they are painted: SORTS of townplan.py.
enum Sort : uint8_t {
    Land, Shoal, Hill, Plough, Corn, Sand, Rock, Snow, Wood, Contour, Hedge, Garden, Pavement, Old, Homes, Trade, Estate,
    Yard, Park, Square, Rim, Water, Pool, Track, Lane, Minor, Major, Red, Island, House, Sight, Open, Deck, Rail, Fade, Sorts
};
enum What : uint8_t { Quarter, Plaza, Green, Street, Landmark, Shop, Waters, Station, Country, RoadNumber, Mansion, Mine };
enum Sign : uint8_t { NoSign, Pub, Cafe, Food, Goods, Play, Books, Church, Home, Museum, Trains, Port, Light, Car, Garage, Post, Police, Care, Press, Air, Bed, Film };
// Not told before she has been there; a stretch of a street to write its name on; a street's whole line, not written.
enum NameFlag : uint8_t { Unseen = 1, Part = 2, Whole = 4 };
enum EdgeFlag : uint16_t { OnFoot = 1, Round = 2 };     // nobody drives there; a roundabout, from a to b only

struct Shape { uint8_t sort, open; uint16_t rings; uint32_t first; uint16_t box[4]; };
struct Name {
    uint8_t what, sign, flags, rank;
    uint16_t at[2];
    float scale, width;                 // from which scale on it shows (pixels a block at 1080 lines); the street's width
    uint32_t first, count, en, ko, key;
};
struct Edge { uint16_t a, b; uint32_t first; uint16_t count, flags; int32_t name; float length, width; };
struct Area { int32_t name; uint32_t rank, first, count; };
static_assert(sizeof(Shape) == 16 && sizeof(Name) == 36 && sizeof(Edge) == 24 && sizeof(Area) == 16, "townplan.py");
struct Spot { double x = 0, z = 0; };

// The file, checked once.
class Sheet {
public:
    bool load(const wchar_t* path, std::string& why);
    bool take(std::vector<uint8_t> bytes, std::string& why);
    bool ready() const { return !raw_.empty(); }
    const Shape* shapes = nullptr;
    const uint32_t* rings = nullptr;            // first point, points
    const uint16_t* points = nullptr;
    const Name* names = nullptr;
    const uint16_t* nodes = nullptr;
    const Edge* edges = nullptr;
    const uint16_t* lines = nullptr;
    const Area* areas = nullptr;
    const char* text = nullptr;
    size_t nshapes = 0, nrings = 0, npoints = 0, nnames = 0, nnodes = 0, nedges = 0, nlines = 0, nareas = 0, ntext = 0;
    double west = 0, south = 0, unit = 1;       // where the numbers count from; blocks in one of them
    double span = 0;                            // blocks either way
    double x(uint16_t v) const { return west + v * unit; }
    double z(uint16_t v) const { return south + v * unit; }
    std::wstring word(const Name& n, bool ko) const;
    const char* key(const Name& n) const { return text + n.key; }
    int area_at(double x, double z, int rank) const;    // the name of the quarter (2) or the place (1) there, -1 none
    int find(const char* key) const;
private:
    std::vector<uint8_t> raw_;
    bool check();
};

// ---- the picture
constexpr int kTile = 256;
constexpr int kLevels = 26;                     // scales, three to a doubling
double level_scale(int level, double ui);       // pixels a block; ui: lines of the screen over 1080
int level_near(double scale, double ui);        // the nearest one
int level_over(double scale, double ui);        // the next one that is not smaller

struct Tile {
    int level = 0, tx = 0, ty = 0;
    std::vector<uint32_t> px;
};
class Tiles {                                   // one per process
public:
    Tiles();
    ~Tiles();
    Tiles(const Tiles&) = delete;
    Tiles& operator=(const Tiles&) = delete;
    void open(std::shared_ptr<const Sheet> sheet, double ui, bool night = false);
    void close();
    bool ready() const;
    // The sheet round (cx, cz) in the middle of a w x h part of a picture `pitch` wide. scale: pixels a block. At a scale
    // of level_scale it is sharp. False: some of it is from a coarser level for now; `version` grows when more is there.
    // wait: until everything is painted.
    bool compose(uint32_t* pix, int pitch, int w, int h, double cx, double cz, double scale, bool wait = false);
    long version() const;
    void trim(size_t bytes);                    // keeps this much
    size_t bytes() const;
    double paint_ms() const;                    // one tile, on the average
private:
    struct Impl;
    std::unique_ptr<Impl> me_;
};
void paint_tile(const Sheet& s, double ui, bool night, Tile& t);     // what the threads do

// ---- names
struct Blot { double x, z, r; };                // a disc nobody writes on: blocks, pixels
// A name that is not on the sheet. r: pixels of whatever stands there already, for the word to keep off.
struct Extra { double x, z; std::wstring text; uint8_t sign, rank; uint32_t colour; float r; };
class Names {
public:
    Names();
    ~Names();
    Names(const Names&) = delete;
    Names& operator=(const Names&) = delete;
    void open(std::shared_ptr<const Sheet> sheet, double ui, bool ko, bool night = false);
    // Everything that gives a name its place besides the scale. The places do not change while this does not.
    void around(std::vector<Blot> blots, std::vector<Extra> extras, std::vector<uint8_t> known);
    struct Hole { int x0, y0, x1, y1; };        // parts of the picture something else lies on
    void draw(uint32_t* pix, int pitch, int w, int h, double cx, double cz, int level, float alpha = 1.f, const std::vector<Hole>& holes = {});
    struct Box { int name; double x0, y0, x1, y1; bool sign; };         // in the picture last drawn, for the test
    const std::vector<Box>& drawn() const;
    size_t placed() const;
    int clashes() const;                        // for the test: words of the scale last drawn that come too near each other
    int at(int px, int py) const;               // the sign under a point of the picture last drawn: a name, -1 none
private:
    struct Impl;
    std::unique_ptr<Impl> me_;
};
void sign_icon(uint32_t* pix, int pitch, int h, double x, double y, double r, uint8_t sign, uint32_t colour, float alpha = 1.f);

// ---- the way
struct Step { double x, z; bool foot; };
class Net {
public:
    void open(std::shared_ptr<const Sheet> sheet);
    bool ready() const { return !nodes_.empty(); }
    // From the street nearest to a point: how far that is (blocks). -1 when there is none within reach.
    struct Hold { int edge = -1; double along = 0, off = 1e9, x = 0, z = 0, yaw = 0; };
    Hold nearest(double x, double z, double reach, double yaw = 1e9) const;     // yaw: rather one that goes this way
    bool target(double x, double z);            // false: no street near it
    void clear() { goal_ = {}; }
    bool active() const { return goal_.edge >= 0; }
    // The way there from (x, z), first point (x, z) itself, last the target. Blocks to go, -1 none.
    double way(double x, double z, bool driving, std::vector<Step>& out) const;
    const Edge& edge(int i) const { return sheet_->edges[size_t(i)]; }
private:
    std::shared_ptr<const Sheet> sheet_;
    struct Node { double x, z; std::vector<int> edges; };
    std::vector<Node> nodes_;
    Hold goal_;
    double tx_ = 0, tz_ = 0;
    void spread(bool driving, std::vector<double>& cost, std::vector<int>& next) const;
    mutable std::vector<double> cost_[2];
    mutable std::vector<int> next_[2];
};

// ---- small things map.cpp draws with too
void line(uint32_t* pix, int w, int h, double x0, double y0, double x1, double y1, double wide, uint32_t rgb, float alpha = 1.f);
void disc(uint32_t* pix, int w, int h, double x, double y, double r, uint32_t rgb, float alpha = 1.f);
} }
