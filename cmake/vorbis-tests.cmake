# Test executables sit outside bin. Keep the executable-relative layout
# identical for Ninja and for Visual Studio's per-configuration directories.
add_executable(vorbis_tests tests/vorbis_tests.cpp)
target_link_libraries(vorbis_tests PRIVATE desktop)
set(audio_test_dir "$<TARGET_FILE_DIR:vorbis_tests>/assets/lib")
add_custom_target(test_audio_runtime
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${audio_test_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:XiphVorbisFile>"
        "${BIN}/assets/lib/LICENSE.txt" "${audio_test_dir}"
    DEPENDS XiphVorbisFile VERBATIM)
add_dependencies(vorbis_tests test_audio_runtime)
add_test(NAME vorbis COMMAND vorbis_tests "${BIN}/assets")

# Each failure runs in a separate process without changing a live game DLL.
# The working directory deliberately contains the working assets/lib.
set(probes "${CMAKE_BINARY_DIR}/vorbis-probes")
add_library(vorbis_stub SHARED tests/vorbis_stub.c)
set_target_properties(vorbis_stub PROPERTIES OUTPUT_NAME vorbisfile
    ARCHIVE_OUTPUT_DIRECTORY "${probes}/incompatible/$<0:>"
    RUNTIME_OUTPUT_DIRECTORY "${probes}/incompatible/assets/lib/$<0:>"
    LIBRARY_OUTPUT_DIRECTORY "${probes}/incompatible/assets/lib/$<0:>")
add_dependencies(vorbis_tests vorbis_stub)
file(GENERATE OUTPUT "${probes}/broken/assets/lib/$<TARGET_FILE_NAME:XiphVorbisFile>" CONTENT "invalid library")
foreach(fault IN ITEMS missing broken incompatible)
    set(probe "${probes}/${fault}/$<TARGET_FILE_NAME:vorbis_tests>")
    add_custom_command(TARGET vorbis_tests POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${probes}/${fault}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:vorbis_tests>" "${probe}" VERBATIM)
    add_test(NAME vorbis_${fault} COMMAND "${probe}" "${BIN}/assets" "${fault}")
    set_tests_properties(vorbis_${fault} PROPERTIES WORKING_DIRECTORY "${BIN}")
endforeach()
