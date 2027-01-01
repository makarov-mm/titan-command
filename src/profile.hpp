#pragma once
#include "battle.hpp"
#include "i18n.hpp"
#include <filesystem>
#include <string>
#include <array>
#include <string_view>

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
// The action names are the default physical letter positions. Only battle
// commands use the bindings. Text, menus and editor shortcuts stay literal.
inline constexpr std::string_view battleKeys="TBGFPKLURJNHQEWASDZXCV";
inline constexpr int bindingCount=int(battleKeys.size());
inline constexpr int frameLimits[]={0,30,45,60,90,120,144,165,240};
struct Preferences {
    int fpsLimit=0,uiScale=100,minimumScale=60;
    bool edgePan=true,colorAssist=false,subtitles=true;
    bool shadows=true,reflections=true,fullEffects=true;
    std::string keys{battleKeys};
    char keyFor(char action) const {
        const auto i=battleKeys.find(action);
        return i<keys.size()?keys[i]:action;
    }
    int actionFor(int key) const {
        if(key<'A' || key>'Z') return key;
        const auto i=keys.find(char(key));
        if(i<battleKeys.size()) return battleKeys[i];
        return battleKeys.find(char(key))==battleKeys.npos?key:0;
    }
    static bool validKeys(std::string_view value) {
        if(value.size()!=battleKeys.size()) return false;
        std::array<bool,26> used{};
        for(char key:value) {
            if(key<'A' || key>'Z' || key=='M' || used[key-'A']) return false;
            used[key-'A']=true;
        }
        return true;
    }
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
    int campaign=1; // First unfinished mission. The final chapter remains replayable.
    Language language=Language::English;
    std::vector<Plan> plans;
    std::filesystem::path file;
    bool readOnly=false, recovered=false;
    void read(const std::filesystem::path& path);
    bool write() const;
    std::string uniqueName(const std::string& base) const;
    static std::filesystem::path defaultPath();
};
inline constexpr const char* localeCodes[]={"en","de","fr","es","it","ru","uk"};
static_assert(std::size(localeCodes)==int(Language::Count));
} // namespace tc
