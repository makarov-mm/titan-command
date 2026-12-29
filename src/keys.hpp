#pragma once
#ifdef _WIN32
#include <windows.h>
#else
// Client::key uses virtual-key values for non-printable keys.
inline constexpr int VK_OEM_PERIOD=190, VK_DECIMAL=110, VK_NUMPAD0=96, VK_NUMPAD9=105;
inline constexpr int VK_BACK=8, VK_TAB=9, VK_RETURN=13, VK_ESCAPE=27, VK_SPACE=32,
    VK_HOME=36, VK_LEFT=37, VK_UP=38, VK_RIGHT=39, VK_DOWN=40,
    VK_F1=112, VK_F2=113, VK_F3=114, VK_F4=115, VK_F5=116, VK_F6=117, VK_F7=118,
    VK_F8=119, VK_F9=120, VK_F11=122, VK_F12=123;
#endif
