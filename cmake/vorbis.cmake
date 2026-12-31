# Build the same self-contained library for the game, demo and tests. Keep
# the C sources outside the MSVC C++ warning and language options.
file(GLOB xiph_sources CONFIGURE_DEPENDS third_party/xiph/ogg/*.c third_party/xiph/vorbis/*.c)
add_library(XiphVorbisFile SHARED ${xiph_sources})
target_include_directories(XiphVorbisFile PRIVATE third_party/xiph/include third_party/xiph/vorbis)
set_target_properties(XiphVorbisFile PROPERTIES
    OUTPUT_NAME vorbisfile
    RUNTIME_OUTPUT_DIRECTORY "${BIN}/assets/lib/$<0:>"
    LIBRARY_OUTPUT_DIRECTORY "${BIN}/assets/lib/$<0:>")
if(WIN32)
    target_sources(XiphVorbisFile PRIVATE third_party/xiph/vorbisfile.def)
    target_compile_definitions(XiphVorbisFile PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    set_target_properties(XiphVorbisFile PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded)
    target_compile_options(XiphVorbisFile PRIVATE /W1)
else()
    target_compile_definitions(XiphVorbisFile PRIVATE HAVE_ALLOCA_H=1)
endif()
configure_file(third_party/xiph/LICENSE.txt "${BIN}/assets/lib/LICENSE.txt" COPYONLY)
