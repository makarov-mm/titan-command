#pragma once
#include "audio.hpp"
#include "radio.hpp"
#include "battle.hpp"
#include "archive.hpp"
#include "duel.hpp"
#include "lan.hpp"
#include "relay.hpp"
#include "net_orders.hpp"
#include "hud.hpp"
#include "models.hpp"
#include "exhibition.hpp"
#include "profile.hpp"
#include "quality.hpp"
#include <deque>
#include <future>
#include <unordered_map>

namespace tc {
void illuminate(Uniforms& scene,const Camera& camera,const Battle& battle);
enum class Panel { None, Maps, Help, Pause, Result, Workshop, Languages, Main, Settings, Editor, Connection, Network, Archive };
enum class Tab { Base, Defense, Designs, Infantry, Vehicles, Naval, Air, Count };
struct Client {
    Battle battle;
    archive::Session archive;
    bool archiveKey(int k,bool shift);
    void recordFrame(bool finish=false);
    void finishSession() {
        recordFrame(true);
        if(editorTest && editorTest->archive.recording) {
            // Write the suspended match's final frame without rebuilding
            // the editor scene while the application is shutting down.
            editorTest->exchange(*this);
            recordFrame(true);
            editorTest->exchange(*this);
        }
        if(networked && duel && duel->ready) duel->leave();
    }
    void playFrame();
    void endPlayback(bool failed=false);
    std::unique_ptr<Exhibition> exhibition;
    Skirmish setup;
    Arena arenaChoice=Arena::Pier;
    // Edits never mutate an active match or the packaged templates.
    struct Cartography {
        std::filesystem::path templates, user;
        struct Entry { SectorMap data; std::filesystem::path path; };
        std::vector<Entry> library;
        SectorMap active, choice, draft;
        std::filesystem::path activeFile, chosenFile;
        std::deque<SectorMap> history,redo;
        std::unique_ptr<Battle> field;
        // A view of the selected file. Never advance it or borrow the running match.
        std::unique_ptr<Battle> landscape;
        std::optional<Vec3> inspection;
        Vec3 overview{};
        Camera survey;
        bool newLandscape=true;
        void prepareLandscape(const Skirmish& setup,Rect window,float clock);
        Camera view;
        Vec2 stroke{};
        Vec3 terrainLast{};
        std::vector<Vec3> terrainStroke;
        std::optional<unsigned> isolated;
        int owner{},brush{},paletteMode{};
        void remember();
        void restore(bool forward);
        Skirmish rules(const Skirmish& setup) const;
        int layer{}, selected=-1, mode{};
        const char* message=nullptr;
        bool discard{};
        int current{},swapPlayer=-1;
        static constexpr int pageSize=8;
        int firstCard() const { return current/pageSize*pageSize; }
        bool writable() const { return !chosenFile.empty() && chosenFile.parent_path()==user; }
        void scan();
        void choose(Arena a,int compact=0);
        void select(int index);
        void cycle(int direction);
        bool save(bool copy);
        bool edit(Vec3 point);
    } charts;
    void applyMapChoice();
    Arena renderedArena=Arena::Count;
    std::vector<titan::TerrainStamp> renderedTerrain;
    struct WorldMesh {
        WorldData data;
        Models models;
        MeshRange plane;
        explicit WorldMesh(titan::Ground ground);
    };
    // At most one CPU build, even while the player holds down an arrow key.
    std::future<std::unique_ptr<WorldMesh>> pendingMesh;
    Arena pendingArena=Arena::Count;
    std::shared_ptr<const titan::TerrainLayer> pendingLayer;
    bool worldReady(titan::Ground ground) const;
    bool prepareMapMesh();
    void loadWorld(titan::Ground terrain);
    void reloadScene();
    void openEditor();
    void openField(bool terrainPalette=false);
    void closeField();
    void rebuildField();
    void fieldClick(Vec2 p,bool right);
    void drawField();
    bool inField() const { return panel==Panel::Editor && charts.field!=nullptr; }
    Camera& panView() {return inField()?charts.view:camera;}
    void drawEditor();
    void editorKey(int key,bool ctrl);
    void editorClick(Vec2 p,bool right);
    std::string_view mapTitle() const;
    void restart(bool demo);
    void startMission(int number);

    int tool{};
    Camera camera;
    WorldData world;
    Models models;
    MeshRange water,studio;
    Hud hud;
    Frame frame;
    Audio audio;
    Radio radio;
    void announce(Line line);
    void speak(std::span<const int> ids,Call call);
    void speak(const Unit& unit,Call call);
    Renderer* renderer{};
    Profile profile;
    QualityTest quality;
    void startQualityPass();
    void qualityPresented();
    void qualityInterrupted() { quality.interrupt(); }
    Plan draft;
    Doctrine workshopDoctrine=Doctrine::Standard;
    int editing=-1, page=0, selectedBuilding=-1;
    bool typing{}, replaceName{}, confirmDelete{}, spinning{};
    float spin{}, clock{};
    Tab tab=Tab::Base;
    Structure placing=Structure::Count;
    int wallAnchor{-1};
    int wallAt(Vec3 p) const;
    std::array<std::vector<Vec4>,groundTiles*groundTiles> tiles;
    struct Trail { Vec3 mid,delta; int drive,tick; float strength; float blood{},snow{}; };
    struct TrailOrigin { Vec3 pos; int step; float blood{}; int lastSeen{}; };
    struct TestScene final : Exhibition {
        using Exhibition::Exhibition;
        std::deque<Trail> tracks;
        std::unordered_map<int,TrailOrigin> origins;
    };
    std::unique_ptr<TestScene> qualityScene;
    std::deque<Trail> trails;
    std::unordered_map<int,TrailOrigin> trailOrigins;
    std::vector<int> selected;
    // Scratch index for drawing. Keep the actual command order intact.
    mutable std::vector<int> orderedSelection;
    const std::vector<int>& selectionIndex() const;
    Formation formationMode{Formation::Box};
    static constexpr const char* formationName(Formation f) {
        return f==Formation::Line?"Line formation":f==Formation::Column?"Column formation":
               f==Formation::Wedge?"Wedge formation":"Box formation";
    }
    static constexpr const char* stanceName(Stance s) {
        return s==Stance::Aggressive?"Aggressive":s==Stance::Hold?"Hold position":"Defensive";
    }
    std::vector<Vec3> berths;
    int nextBerthCheck{};
    std::array<std::vector<int>,10> groups;
    struct Selection {
        int kind, count{};
        const Unit* exemplar;
        float hp{}, maxHp{};
    };
    std::vector<Selection> composition() const;
    void selectType(int kind,bool allVisible);
    int lastUnit=-1, bunkerPress=-1;
    Vec2 lastUnitAt{};
    std::uint64_t lastUnitClick{};
    Panel panel = Panel::None, previous = Panel::None;
    Vec2 cursor{-1,-1}, origin{}, last{};
    // UI clicks commit on release. Map gestures still start on mouse-down.
    struct Click {
        Panel panel{};
        Tab tab{};
        int action=-1;
        Vec2 at{};
        bool shift{},ctrl{};
        Rect region{};
    } held;
    float clickUntil{};
    void dispatchPress(int button,bool shift,bool ctrl);
    float dragHeight{};
    Vec3 marker{};
    float markerAge = 2, noticeTime{}, fps{};
    std::string notice;
    bool dragging{}, panning{}, mapping{}, muted{}, hideUI{}, reportFPS{}, attackMode{}, staging=true;
    bool quit{}, screenshot{}, targeting{}, harvesting{}, bunkering{};
    int markerTeam{}, hoverId{-1};

    void reset(Arena arena,bool demo=false,Skirmish options={},const SectorMap* chosen=nullptr);
    // Real time drives the camera and interface. Only the fixed simulation
    // step budget scales when fast-forwarding a local match.
    double tickBudget{};
    int gameSpeed=1;
    bool speedAvailable() const { return !networked && !archive.playing && !staging && battle.winner<0; }
    void advanceFrame(float elapsed);
    void update(float seconds);
    void stepWorld();
    void startTraining();
    void trainStep(bool skip=false);
    int lessonTarget() const;
    void drawTraining();
    bool training() const { return battle.settings.mission==trainingMission; }
    void tick();
    void compose();
    std::deque<Trail> menuTrails;
    std::unordered_map<int,TrailOrigin> menuOrigins;
    void groundMarks(const Battle&,const Camera&,bool title);
    void drawDust(const Battle&,const Camera&,bool title,bool reduced=false);
    void drawWeather(const Battle&,const Camera&,bool reduced=false);
    void drawHud();
    void drawPanel();
    bool networked{},addressFocused{};
    bool chatting{},chatError{};
    std::string chatDraft;
    bool chatAvailable() const {
        return networked && duel && duel->ready && (panel==Panel::None || panel==Panel::Pause);
    }
    void closeChat() { chatting=chatError=false;chatDraft.clear(); }
    void chatKey(int key);
    void drawChat();
    std::string duelAddress,networkPort=std::to_string(Duel::defaultPort);
    bool portFocused{},replacePort{};
    enum class SeatKind { Closed, Human, Computer };
    std::array<SeatKind,maxPlayers> networkSlots{};
    // A test skirmish temporarily exchanges its state with the editor.
    struct EditorSession {
        Battle game;
        Cartography maps;
        Skirmish setup;
        archive::Session archive;
        std::unique_ptr<Exhibition> exhibition;
        Camera cam;
        std::vector<int> selected;
        std::array<std::vector<int>,10> groups;
        std::array<SeatKind,maxPlayers> slots{};
        std::deque<Trail> trails,menuTrails;
        std::unordered_map<int,TrailOrigin> origins,menuOrigins;
        Tab tab{};
        Formation formation{};
        Panel previous{};
        Arena arena{};
        int selectedBuilding=-1,speed=1,page{},seat{};
        bool title{},resume{},staging{},hideUI{};
        void exchange(Client& client);
    };
    std::unique_ptr<EditorSession> editorTest;
    void previewEditor(bool launch);
    void returnToEditor();
    void editorSky(bool night);
    std::string routeReport() const;
    struct Roster {
        Skirmish rules;
        int humans{};
        void keep(int active);
        bool valid() const { return humans>1 && (humans&1) && rules.valid(); }
    };
    void resetNetworkSlots(int mask=3);
    Roster networkRoster() const;
    struct InternetLobby {
        bool enabled{};
        std::string url,code;
        std::shared_ptr<RoomRelay> service;
        bool busy() const {return service && service->state()!=RoomRelay::Directory;}
    } internetLobby;
    void pollInternet();
    bool internetAction(int action);
    int lanPage{};
    LanDiscovery lan;
    bool lobbyAction(int action);
    void lobbyKey(int key);
    void drawLobby();
    bool directSetup() const { return setup.players==2 && charts.chosenFile.empty(); }
    std::unique_ptr<Duel> duel;
    NetOrders orders();
    bool software=false, mainBackground=false, canContinue=false;
    int focusMenu=0;
    Panel optionsReturn=Panel::Main;
    bool bindingPage=false;
    int bindingEdit=-1,bindingConflict=-1;
    bool bindingKey(int k);
    std::string bindingHint(std::string_view text) const;
    void goHome(bool keepMatch);
    void showSettings();
    void applyPreferences();
    void drawFront();
    bool frontKey(int k);
    int frontAction(Vec2 pos) const;
    bool frontActivate(int a);
    void soundscape(float seconds);
    float ambienceDelay{},mechanicalDelay{},impactGuard{},nextServiceSound{};
    void drawWorkshop();
    void pointer(Vec2 p);
    void press(int button,bool shift,bool ctrl=false);
    void release(int button,bool shift);
    void key(int key,bool ctrl,bool shift);
    void character(wchar_t ch);
    int reportSeat{};
    struct ReportView {
        int metric{};
        unsigned hidden{};
        bool summary{};
    } reportView;
    void loseFocus();
    void cancelDrag();
    const char* toolIssue(int id) const;
    void prepareSetup();
    void togglePanel(Panel target);
    void selectAll();
    void produce(Role role,Design design={},std::string planName={},int quantity=1,bool cancel=false);
    int refitting=-1, refitPad=-1;
    const Unit* refitTarget() const;
    void chooseRefit(int pad=-1);
    bool tabAvailable(Tab category) const;
    void orderCard(int i,bool batch=false,bool cancel=false);
    int toolTarget() const;
    int hitCity(Vec2 p) const;
    struct Aim {
        Vec3 point{};
        int enemy=-1, friendly=-1, city=-1;
    };
    enum class Support { None, RepairUnit, RepairBuilding, Capture };
    Aim aim(Vec2 p,bool map,bool demolish=false) const;
    Support support(const Aim& target) const;
    const Mineral* oreAt(Vec3 point) const;
    Vec3 movePoint(Vec2 p,bool map,Vec3 destination) const;
    const Mineral* harvestTarget(const Aim& pick) const;
    bool canCommand() const;
    bool attackCursor() const;
    int bunkerTarget(Vec2 p) const;
    int entryTarget(const Aim& pick) const;
    bool exitShelter();
    const Building* rallyProducer() const;
    void order(Vec2 p,bool engage,bool ctrl=false,bool append=false);
    void keepHarvestersSeparate();
    void focusSquad();
    void commandMessage(std::string s,bool error=false);
    float scale() const {
        const float base=std::min(camera.width/1390.f,camera.height/820.f);
        // Keep full-page editors and the narrowest split panels on screen.
        const bool fixed=panel==Panel::Workshop || panel==Panel::Editor || panel==Panel::Main;
        const float limit=fixed?base:std::min(camera.width/1300.f,camera.height/746.f);
        return std::min(base*(profile.prefs.uiScale*.01f),limit);
    }
    Rect minimap() const;
    bool onMap(Vec2 p) const;
    Vec2 mini(Vec3 p) const;
    Vec3 mapPosition(Vec2 p) const;
    int hit(Vec2 p,int team) const;
    int hitBuilding(Vec2 p,int team) const;
    int action(Vec2 p) const;
    bool activate(int button);
    void syncPausePanel();
    bool canResume() const {
        return !networked || (duel->ready && (duel->pauseOwner()<0 || duel->pauseOwner()==duel->seat));
    }
    bool playing() const { return networked || (panel==Panel::None && !staging); }
    bool showingFinalBlast() const;
    bool buildingMode() const { return placing!=Structure::Count; }
    Vec3 buildPoint() const;
    void openWorkshop(int index=-1);
    void savePlan(bool duplicate=false);
    void removePlan();
    void chooseLanguage(Language value);
    std::string_view t(std::string_view key) const { return tr(key,profile.language); }

};
} // namespace tc
