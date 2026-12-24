/* stb_vorbis (stb_vorbis.c, unchanged; public domain or MIT, see the end of that file): the Ogg Vorbis decoder the
   sound mod uses to play the games' own music and ambience tracks from the player's install. Memory decoding only,
   mono or stereo. Its own warnings are not ours to fix. */
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_COMMENTS       // (nobody asks for them, and a damaged length would have 2 GB reserved and written)
#define STB_VORBIS_MAX_CHANNELS 2
#pragma warning(push, 0)
#include "stb_vorbis.c"
#pragma warning(pop)
