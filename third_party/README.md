# third_party

Source of the libraries of the original game that Deponia 1 needs, at the versions found in the original's executable
(`THIRD_PARTY.md` has the evidence). Each is the upstream release or tag, trimmed of its tests, documents and build files;
`tools/build_third_party.py` builds them as static libraries in `build/third_party/<bits>/`.

| Directory | Upstream | Tag | License |
|---|---|---|---|
| `libwebp` | https://github.com/webmproject/libwebp | v0.5.0 (37f0494) | BSD 3-clause |
| `opus` | https://github.com/xiph/opus | v1.1 (65471dd) | BSD 3-clause |
| `opusfile` | https://github.com/xiph/opusfile | v0.7 (51c5c36) | BSD 3-clause |
| `ogg` | https://github.com/xiph/ogg | v1.3.2 (36606a0) | BSD 3-clause |
| `harfbuzz` | https://github.com/harfbuzz/harfbuzz | 1.8.8 (63be5dc) | MIT (Old MIT) |
| `libvpx` | https://github.com/webmproject/libvpx | v1.7.0 (f80be22) | BSD 3-clause |
| `vorbis` | https://github.com/xiph/vorbis | v1.3.5 (f409320) | BSD 3-clause |
| `libtheora` | https://github.com/xiph/theora | v1.1.1 (7ffd8b2) | BSD 3-clause |
| `openh264` | https://github.com/cisco/openh264 | v2.4.1 (c59550a) | BSD 2-clause |
| `faad2` | https://github.com/knik0/faad2 | 2.10.1 (3918dee) | GPL 2 (see below) |
| `SDL2` | https://github.com/libsdl-org/SDL | release-2.30.9 (c98c4fb) | zlib |
| `freetype` | https://github.com/freetype/freetype | VER-2-8 (2.8.0, a12a344) | FreeType License (FTL) |
| `lua54` | https://www.lua.org/ftp/lua-5.4.0.tar.gz | 5.4.0 (sha256 eac0836e...) | MIT |

Not changed: the files are as upstream (see each `COPYING`; FreeType: `FTL.TXT`). FreeType is the `include/` and `src/` of the release without its
`src/tools` and build files; all its modules are built (the default `ftmodule.h`). HarfBuzz is `src/` of the release (with the UCDN
Unicode functions and the FreeType glue, built with HAVE_OT, HAVE_FALLBACK, HAVE_UCDN, HAVE_FREETYPE). The libraries of the original that the game data does not use
(Assimp, Spine, Box2D bindings, curl, mysql++ ...) are not here.

`libvpx` is the VP8 decoder only (vp8/, vpx/, vpx_dsp/, vpx_mem/, vpx_scale/, vpx_util/ of the release, without the encoder, the assembler files and the files of
other CPUs). It is not a library of the original: its FFmpeg decodes VP8 with its own code. It stands in for that decoder (the movies are the same
VP8 files). The headers in `libvpx/generated/` are what `configure --target=generic-gnu --disable-vp9 --disable-vp8-encoder --disable-multithread`
and `build/make/rtcd.pl --arch=generic` make (`vpx_version.h` by hand, "v1.7.0"), so that the library is built without `make`.

`libtheora`, `openh264` and `faad2` are the decoders for the movies of The Whispered World Special Edition (`videos/video.vv013` and `vv016` are Theora,
`vv019` is H.264 with AAC; the other games' movies are VP8 and Vorbis). They are not libraries of the original either: its FFmpeg 2.8 decodes them with its own code.
`libtheora` is the decoder of the release (`lib/` without the encoder, the x86 and ARM code, `include/theora/`); `openh264` is the decoder only (`codec/api`,
`codec/common`, `codec/decoder`, built without its assembler: only the C++ files are compiled); `faad2` is `libfaad/` (with its `codebook/` tables) and `include/neaacdec.h`. Build them with `tools/build_third_party.py theoradec openh264 faad`. FAAD2 is GPL 2: the player that uses it is
for study, as the other parts are; ScummVM's own AAC decoder (faad2 is optional there too) replaces it in the engine module. The wrapper that the player uses is
`src/vis-5.0.1-2017/TMovieCodecs.{h,cpp}` (one class for each codec, behind `TVideoDecoder` and `TAudioDecoder`).

`SDL2` is `include/`, `src/` and the CMake files of the release, built with cmake and ninja (`tools/build_third_party.py sdl2`) for the standalone player
(`SDL=1 tools/build.sh 5.0.1-2017`). The original has SDL2 ~2.0.4 (THIRD_PARTY.md); a newer 2.x is used because the old sources do not build with a current
compiler - the API the player uses is the same.

`lua54` is `src/` of Lua 5.4.0 without `lua.c` and `luac.c`: the Lua of Night of the Rabbit's executable (its `$LuaVersion` string says "Lua 5.4.0  Copyright (C) 1994-2020"). The other games run Lua 5.1 (ScummVM's `common/lua`); `src/vis-5.0.3-2023` is built against this one (`tools/tbuild.py ... --game 5.0.3`). The files are compiled as C++ (all of them, so that the names match the engine's); no change to the sources.
