#pragma once
#include "battle.hpp"
#include "i18n.hpp"
#include <filesystem>
#include <string>

namespace tc {
struct Plan {
    std::string name;
    Design design;
    Role role() const { return design.platform==1?Role::Gunboat:design.platform==2?Role::Helicopter:
        design.harvester?Role::Harvester:Role::Custom; }
    bool operator==(const Plan&) const = default;
};

unsigned long processId();
#ifdef __APPLE__
inline constexpr const char* graphicsNames[]={"Automatic","Metal","OpenGL"};
#else
inline constexpr const char* graphicsNames[]={"Automatic","DX11","DX11 Lite","Vulkan","DX12","OpenGL","WARP"};
#endif
inline constexpr int graphicsCount=int(std::size(graphicsNames));
struct Preferences {
    int master=80, effects=85, voices=85, interfaceLevel=75, ambience=55, music=60;
    int panSpeed=100;
    int graphics=0, mouseSpeed=150;
#ifdef __APPLE__
    bool msaa=true;
    int rayQuality=1; // Off, balanced, full resolution
#else
    bool rt=true;
#endif
    bool fullscreen=true, fps=false;
    bool operator==(const Preferences&) const = default;
};

struct Profile {
    Preferences prefs;
    Language language=Language::English;
    std::vector<Plan> plans;
    std::filesystem::path file;
    void read(const std::filesystem::path& path);
    bool write() const;
    std::string uniqueName(const std::string& base) const;
    static std::filesystem::path defaultPath();
};
inline constexpr const char* localeCodes[]={"en","de","fr","es","it","ru","uk"};
static_assert(std::size(localeCodes)==int(Language::Count));
} // namespace tc
