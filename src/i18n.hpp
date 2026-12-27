#pragma once

#include <span>
#include <string_view>

namespace tc {

enum class Language { English, German, French, Spanish, Italian, Russian, Ukrainian, Count };

// Keys are the English UI strings. On a miss the returned view refers to key.
std::string_view tr(std::string_view key, Language lang);
std::string_view shortName(std::string_view key, Language lang);
const char* languageName(Language lang);
bool hasTranslation(std::string_view key);
std::span<const std::string_view> translationKeys();

} // namespace tc
