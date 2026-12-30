// machine_paint.cpp prints the telephone directory; the gallery has none.
namespace trmod { namespace exchange {
int people() { return 0; }
const PersonRow& person(int) { static PersonRow row{}; return row; }
const char* Exchange::street(int) const { return ""; }
}  }
