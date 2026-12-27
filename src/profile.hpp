#pragma once
#include "battle.hpp"
#include "i18n.hpp"
#include <filesystem>
#include <string>

namespace tc {
struct Plan {
    std::string name;
    Design design;
    bool operator==(const Plan&) const = default;
};

struct Profile {
    Language language=Language::English;
    std::vector<Plan> plans;
    std::filesystem::path file;
    void read(const std::filesystem::path& path);
    bool write() const;
    static std::filesystem::path defaultPath();
};
inline constexpr const char* localeCodes[]={"en","de","fr","es","it","ru","uk"};
static_assert(std::size(localeCodes)==int(Language::Count));
} // namespace tc
