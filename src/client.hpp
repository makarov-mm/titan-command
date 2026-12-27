#pragma once
#include "audio.hpp"
#include "battle.hpp"
#include "hud.hpp"
#include "models.hpp"
#include "profile.hpp"

namespace tc {
enum class Panel { None, Maps, Help, Pause, Result, Workshop, Languages };
enum class Tab { Base, Defense, Units, Designs };
struct Client {
    Battle battle;
    Camera camera;
    WorldData world;
    Models models;
    MeshRange water,studio;
    Hud hud;
    Frame frame;
    Audio audio;
    Renderer* renderer{};
    Profile profile;
    Plan draft;
    int editing=-1, page=0, selectedBuilding=-1;
    bool typing{}, replaceName{}, confirmDelete{}, spinning{};
    float spin{}, clock{};
    Tab tab=Tab::Base;
    Structure placing=Structure::Count;
    std::array<std::vector<Vec4>,256> tiles;
    std::vector<int> selected;
    std::vector<Vec3> berths;
    int nextBerthCheck{};
    std::array<std::vector<int>,10> groups;
    Panel panel = Panel::None, previous = Panel::None;
    Vec2 cursor{-1,-1}, origin{}, last{};
    Vec3 marker{};
    float markerAge = 2, noticeTime{}, fps{};
    std::string notice;
    bool dragging{}, panning{}, mapping{}, muted{}, hideUI{}, reportFPS{}, attackMode{}, staging=true;
    bool quit{}, screenshot{};
    int markerTeam{}, hoverId{-1};

    void reset(Arena arena,bool demo=false);
    void update(float seconds);
    void tick();
    void compose();
    void groundMarks();
    void drawHud();
    void drawPanel();
    void drawWorkshop();
    void pointer(Vec2 p);
    void press(int button,bool shift);
    void release(int button,bool shift);
    void key(int key,bool ctrl,bool shift);
    void character(wchar_t ch);
    void cancelDrag();
    void togglePanel(Panel target);
    void selectAll();
    void produce(Role role,Design design={},std::string planName={});
    void order(Vec2 p,bool engage);
    void focusSquad();
    void commandMessage(std::string s,bool error=false);
    float scale() const { return std::min(camera.width/1390.f,camera.height/820.f); }
    Rect minimap() const;
    Vec2 mini(Vec3 p) const;
    Vec3 mapPosition(Vec2 p) const;
    int hit(Vec2 p,int team) const;
    int hitBuilding(Vec2 p,int team) const;
    int action(Vec2 p) const;
    bool activate(int button);
    bool playing() const { return panel==Panel::None && !staging; }
    bool buildingMode() const { return placing!=Structure::Count; }
    Vec3 buildPoint() const;
    void openWorkshop(int index=-1);
    void savePlan(bool duplicate=false);
    void removePlan();
    void chooseLanguage(Language value);
    std::string_view t(std::string_view key) const { return tr(key,profile.language); }
    const Building* busyBuilding() const;
};
} // namespace tc
