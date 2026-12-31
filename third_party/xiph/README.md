# Xiph.Org audio sources

The Windows project and macOS CMake target compile the same C sources.
Both distributions include the notices in `LICENSE.txt`.

Sources from [Xiph.Org](https://xiph.org/downloads/) verified against the published SHA-256 values.

- [libogg 1.3.6](https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.xz) `5c8253428e181840cd20d41f3ca16557a9cc04bad4a3d04cce84808677fa1061`
- [libvorbis 1.3.7](https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz) `b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b`

The public headers are under `include/`. The `ogg/` directory contains
the two source files and CRC table from libogg's `src/`. The `vorbis/`
directory contains the library headers and the VORBIS_SOURCES and
VORBISFILE_SOURCES lists from libvorbis's `lib/CMakeLists.txt`.
The Windows export list is the upstream `win32/vorbisfile.def`.
