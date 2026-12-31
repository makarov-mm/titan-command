/* Valid shared library with no Vorbis entry points. Used only in a test directory. */
#ifdef _WIN32
__declspec(dllexport)
#endif
int test_library(void) { return 1; }
