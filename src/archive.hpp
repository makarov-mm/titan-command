#pragma once

#include "battle.hpp"
#include <cstdint>
#include <span>

namespace tc { enum class Panel; struct Client; }
namespace tc::archive {
using Bytes=std::vector<std::uint8_t>;
inline constexpr std::size_t maxBytes=32u*1024*1024;

// One complete, pointer-free simulation snapshot. Failure leaves both outputs intact.
Bytes encode(const Battle& battle,const SectorMap& map);
bool decode(std::span<const std::uint8_t> data,Battle& out,SectorMap& map);

// File lists hold lightweight metadata. Only the inspected page needs decoding.
struct Entry {
    std::filesystem::path file;
    std::filesystem::file_time_type modified;
    std::string date,label,map;
    bool automatic{},checked{},valid{};
    Arena arena{};
    Doctrine doctrine{};
    int turn{},compact{},mission{},seconds{},players{};
    struct Mark { Vec3 pos; int color; bool building; };
    std::vector<Mark> marks;
};

struct Browser {
    enum class Dialog { None, Save, ConfirmLoad, ConfirmDelete };
    Dialog dialog{};
    Panel origin{};
    bool film{};
    std::vector<Entry> files;
    int index{};
    std::string name;
    const char* message{};
};

void updateResume(Client& client);
void continueLatest(Client& client);
void open(Client& client);
void key(Client& client,int key);
void click(Client& client,int button);
void draw(Client& client);
void autosave(Client& client,bool beginning=false);

struct Session {
    Browser browser;
    bool savedMatch{};
    bool recording{},playing{},paused{},dirty{},stepping{},ended{};
    int speed=1,nextFrame{},lastFrame=-1;
    std::size_t cursor{},lastOffset{};
    Bytes film,restore;
    std::filesystem::path playback,checkpoint,returnMapFile;
    bool returnHome{},returnPause{},returnResult{},resumeMatch{},returnStaging{};
};
} // namespace tc::archive
