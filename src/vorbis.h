// The interface of stb_vorbis (stb_vorbis.c, Sean Barrett, public domain or MIT: see the end of that file), for
// decoding Ogg Vorbis files held in memory. The decoder itself is compiled once, in vorbis.c.
#pragma once
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY
