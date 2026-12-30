#pragma once

namespace tc {
// A distribution choice. The --demo command line flag only controls autoplay.
#if defined(TC_DEMO_EDITION) && TC_DEMO_EDITION
inline constexpr bool demoEdition=true;
#else
inline constexpr bool demoEdition=false;
#endif
inline constexpr const char* profileFolder=demoEdition?"TitanCommandDemo":"TitanCommand";
} // namespace tc
