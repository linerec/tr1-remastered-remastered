// JOY keep. Shared only on the town control thread.
#pragma once
namespace trmod { namespace keep {
enum Mark : unsigned {
    Tea=1, Moon=2, Gone=4, Gull=8, Bird=16, Saucer=32, Won=64, Orange=128,
    Power=256, Sock=512, Delivered=1024, Fair=2048, Beach=4096, Mail=8192,
    Mate=16384, Parcel=32768, Posted=65536
};
struct Book {
    unsigned tag=0x3150454b, marks=0;
    int shift=-1, saturday=-1, boots=0, door=0;
    int roofsTicks=0, roofsGround=0; // DAGGER roofs
};
inline Book book;
inline bool dirty=false;
inline unsigned reply=0;
inline bool has(Mark bit) { return (book.marks&bit)!=0; }
inline void mark(Mark bit) {
    if(!has(bit)) { book.marks|=bit; dirty=true; }
    if(bit==Mail || bit==Sock) reply=bit;
}
} }
