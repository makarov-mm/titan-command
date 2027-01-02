// Included from archive.cpp so browsing, quick keys and playback share one codec.
namespace archive {
namespace {
constexpr int perPage=6;
using Dialog=Browser::Dialog;

std::string dateOf(fs::file_time_type modified) {
    using namespace std::chrono;
    const auto offset=duration_cast<seconds>(modified.time_since_epoch())-
                      duration_cast<seconds>(fs::file_time_type::clock::now().time_since_epoch());
    const auto instant=system_clock::to_time_t(system_clock::now()+offset);
    std::tm local{};
#ifdef _WIN32
    if(localtime_s(&local,&instant)) return {};
#else
    if(!localtime_r(&instant,&local)) return {};
#endif
    char date[32]{};
    std::strftime(date,sizeof(date),"%Y-%m-%d   %H:%M",&local);
    return date;
}
std::string elapsed(int seconds) {
    const auto two=[](int n){return (n<10?"0":"")+std::to_string(n);};
    return two(seconds/3600)+":"+two(seconds/60%60)+":"+two(seconds%60);
}

// Only the first frame supplies the replay thumbnail. Skip subsequent blocks
// by length, so browsing never reads 256 MiB into memory for each film.
Bytes firstFrame(const fs::path& path,int& duration,int& startTick) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    const std::streamoff n=in.tellg();
    require(n>12 && std::uint64_t(n)<=maxFilm);
    in.seekg(0);
    auto word=[&] {
        unsigned value{};
        require(bool(in.read(reinterpret_cast<char*>(&value),sizeof(value))));
        return value;
    };
    require(word()==filmTag);
    Bytes bytes;
    int last=-1;
    std::streamoff remaining=n-4;
    while(remaining>0) {
        const auto tick=word(),length=word();
        remaining-=8;
        require(tick<=500000000u && int(tick)>last && (last<0 || int(tick)-last<=tickRate*2));
        require(length>=64 && length<=maxBytes && remaining>=std::streamoff(length));
        if(last<0) {
            startTick=int(tick);
            bytes.resize(length);
            require(bool(in.read(reinterpret_cast<char*>(bytes.data()),length)));
        } else in.seekg(length,std::ios::cur);
        last=int(tick);
        remaining-=length;
    }
    duration=(last-startTick)/tickRate;
    return bytes;
}
void inspect(Client& c,Entry& e,bool film) {
    if(e.checked) return;
    e.checked=true;
    try {
        e.date=dateOf(e.modified);
        e.label=e.automatic?c.t("Autosave"):film?c.t("Replay"):std::string_view{};
        if(e.label.empty()) e.label=saveLabel(e.file);
        if(e.label.empty()) e.label=c.t("Quick save");
        require(fs::is_regular_file(fs::symlink_status(e.file)));
        int first=-1;
        const auto bytes=film?firstFrame(e.file,e.seconds,first):readFile(e.file,false);
        ViewState view;
        Battle game;
        SectorMap map;
        readCheckpoint(bytes,view,game,map);
        if(film) require(first==game.ticks);
        else e.seconds=game.ticks/tickRate;
        e.arena=map.arena;
        e.compact=map.compact;
        e.map=map.name;
        if(map==stockMap(map.arena,map.compact))
            e.map=map.compact?c.t(map.name):c.t(maps[int(map.arena)]);
        e.turn=view.turn;
        e.doctrine=game.settings.doctrine[0];
        e.mission=game.settings.mission;
        e.players=game.settings.players;
        // Never show a hostile army that the saved commander could not see.
        for(const auto& site:game.buildings)
            if((game.allied(0,site.team) || game.canSee(0,site.pos)) && e.marks.size()<512)
                e.marks.push_back({site.pos,game.settings.colors[site.team],true});
        for(const auto& u:game.units)
            if((game.allied(0,u.team) || game.canSeeUnit(0,u)) && e.marks.size()<768)
                e.marks.push_back({u.pos,game.settings.colors[u.team],false});
        e.valid=true;
    } catch(const std::exception&) {
        // Keep a damaged entry selectable for deletion.
        e.map=c.t("Unreadable file");
    }
}
Entry* current(Browser& b) {
    return b.index>=0 && b.index<int(b.files.size())?&b.files[b.index]:nullptr;
}
void select(Client& c,int index) {
    auto& b=c.archive.browser;
    b.index=std::clamp(index,0,std::max(0,int(b.files.size())-1));
    b.message=nullptr;
    const int first=b.index/perPage*perPage;
    for(int i=first;i<std::min(int(b.files.size()),first+perPage);++i)
        inspect(c,b.files[i],b.film);
}
void refresh(Client& c,bool film,int index=0,const fs::path& file={}) {
    auto& b=c.archive.browser;
    b.film=film;
    b.files.clear();
    b.index=0;
    b.message=nullptr;
    if(c.profile.file.empty()) return;
    try {
        b.files=collect(c,film);
        if(!file.empty())
            for(int i=0;i<int(b.files.size());++i) if(b.files[i].file==file) {index=i;break;}
        select(c,index);
    } catch(const std::exception&) { b.message="Load failed"; }
}
bool hasMatch(const Client& c) {
    return (!c.mainBackground || c.canContinue) && c.battle.winner<0;
}
void dismiss(Client& c) {
    auto& b=c.archive.browser;
    c.typing=c.replaceName=false;
    if(b.dialog!=Dialog::None) {
        b.dialog=Dialog::None;
        return;
    }
    c.panel=b.origin;
    if(c.panel==Panel::Main) updateResume(c);
    b={};
}
void execute(Client& c,bool confirmed=false) {
    auto& b=c.archive.browser;
    auto* entry=current(b);
    if(b.dialog==Dialog::Save) {
        try {
            const auto begin=b.name.find_first_not_of(' ');
            const auto label=begin==std::string::npos?std::string{}:
                b.name.substr(begin,b.name.find_last_not_of(' ')-begin+1);
            const auto saved=persist(c,checkpoint(c),false,label);
            dismiss(c);
            refresh(c,false,0,saved);
            if(!b.message) b.message="Battle saved";
        } catch(const std::exception&) { b.message="Save failed"; }
        return;
    }
    if(!entry) return;
    const auto dialog=b.dialog;
    b.dialog=Dialog::None;
    try {
        // If another instance has replaced an autosave since the list was
        // opened, a stale confirmation must never delete the newer file.
        require(fs::is_regular_file(fs::symlink_status(entry->file)) &&
                fs::last_write_time(entry->file)==entry->modified);
        if(dialog==Dialog::ConfirmDelete) {
            if(confirmed) {
                require(fs::remove(entry->file));
                refresh(c,b.film,b.index);
            }
            return;
        }
        if(!entry->valid) return;
        if(!confirmed && !b.film && hasMatch(c)) {
            b.dialog=Dialog::ConfirmLoad;
            return;
        }
        auto data=readFile(entry->file,b.film);
        if(b.film) {
            c.panel=b.origin;
            startFilm(c,std::move(data));
            c.archive.playback=entry->file;
        } else {
            apply(c,data,true);
            c.archive.checkpoint=entry->file;
            c.commandMessage("Battle loaded");
        }
        b={};
    } catch(const std::exception&) {
        if(c.archive.playing) c.endPlayback(true);
        c.panel=Panel::Archive;
        b.message=dialog==Dialog::ConfirmDelete?"Delete failed":b.film?"Replay unavailable":"Load failed";
    }
}
void nameSave(Client& c) {
    if(!hasMatch(c)) return;
    auto& b=c.archive.browser;
    b.dialog=Dialog::Save;
    b.name.clear();
    b.message=nullptr;
    c.typing=true;
    c.replaceName=false;
}

constexpr Rect frameArea{0,0,1152,702},back{958,20,168,47},saves{26,86,315,49},replays{350,86,315,49},
               prev{26,596,61,44},next{96,596,61,44},newSave{386,596,279,44},removeItem{692,596,172,44},
               launch{873,596,253,44},cancel{343,375,213,50},confirm{570,375,239,50};
Rect row(int i) {return {26,151+i*73.f,639,66};}
Vec2 origin(const Client& c) {
    return Vec2{c.camera.width,c.camera.height}*(.5f/c.scale())-Vec2{frameArea.w,frameArea.h}*.5f;
}
} // namespace

void updateResume(Client& c) {
    auto& available=c.archive.savedMatch;
    available=false;
    if(!c.profile.file.empty() && !c.canContinue) {
        try { available=!collect(c,false).empty(); }
        catch(const std::exception&) {} // The library reports errors when explicitly opened.
    }
    if(!available && !c.canContinue && c.focusMenu==frontRows) c.focusMenu=0;
}

void continueLatest(Client& c) {
    if(c.panel!=Panel::Main || c.canContinue || !c.archive.savedMatch) return;
    try {
        apply(c,readArchive(c,false,false),true);
        c.commandMessage("Battle loaded");
    } catch(const std::exception&) {
        open(c);
        c.archive.browser.message="Load failed";
    }
}

void autosave(Client& c,bool beginning) {
    constexpr int interval=5*60*tickRate;
    const auto& game=c.battle;
    const int mission=game.settings.mission;
    if(c.profile.file.empty() || c.networked || c.archive.playing || c.mainBackground || game.winner>=0) return;
    if(beginning?mission==0 || game.ticks!=0:game.ticks<=0 || game.ticks%interval!=0) return;
    try {
        const auto dir=location(c,false,true);
        fs::create_directories(dir);
        const auto slot=beginning?"start":std::to_string((game.ticks/interval-1)%3+1);
        writeAtomic(dir/("op-"+(mission==trainingMission?"training":std::to_string(mission))+"-"+slot+".tcsave"),checkpoint(c));
    } catch(const std::exception&) { c.commandMessage("Save failed",true); }
}
void open(Client& c) {
    if(c.networked || c.archive.playing ||
       (c.panel!=Panel::Main && c.panel!=Panel::Pause && c.panel!=Panel::Result)) return;
    auto& b=c.archive.browser;
    b={};
    b.origin=c.panel;
    c.cancelDrag();
    c.typing=c.replaceName=false;
    c.panel=Panel::Archive;
    refresh(c,false);
}
void key(Client& c,int k) {
    auto& b=c.archive.browser;
    if(k==VK_F12) {c.screenshot=true;return;}
    if(k==VK_ESCAPE) {dismiss(c);return;}
    if(b.dialog!=Dialog::None) {
        if(k==VK_RETURN) execute(c,true);
        else if(k==VK_BACK && c.typing && !b.name.empty()) {
            auto pos=b.name.size()-1;
            while(pos && (static_cast<unsigned char>(b.name[pos])&0xc0)==0x80) --pos;
            b.name.resize(pos);
        }
        return;
    }
    if(k==VK_TAB) refresh(c,!b.film);
    else if(k==VK_LEFT || k==VK_RIGHT) {
        const int page=b.index/perPage+(k==VK_LEFT?-1:1);
        if(page>=0 && page*perPage<int(b.files.size())) select(c,page*perPage);
    } else if(k==VK_UP || k==VK_DOWN) select(c,b.index+(k==VK_UP?-1:1));
    else if(k==VK_F7) nameSave(c);
    else if(k==VK_RETURN) execute(c);
}
void click(Client& c,int button) {
    if(button==1) {dismiss(c);return;}
    if(button!=0) return;
    const auto mouse=c.cursor/c.scale()-origin(c);
    auto& b=c.archive.browser;
    if(b.dialog!=Dialog::None) {
        if(cancel.contains(mouse)) dismiss(c);
        else if(confirm.contains(mouse)) execute(c,true);
        return;
    }
    if(back.contains(mouse)) dismiss(c);
    else if(saves.contains(mouse) || replays.contains(mouse)) refresh(c,replays.contains(mouse));
    else if(prev.contains(mouse) || next.contains(mouse)) key(c,prev.contains(mouse)?VK_LEFT:VK_RIGHT);
    else if(newSave.contains(mouse)) nameSave(c);
    else if(launch.contains(mouse)) execute(c);
    else if(removeItem.contains(mouse) && current(b)) {
        b.message=nullptr;
        b.dialog=Dialog::ConfirmDelete;
    } else for(int i=0;i<perPage;++i) {
        const int index=b.index/perPage*perPage+i;
        if(row(i).contains(mouse) && index<int(b.files.size())) { select(c,index);break; }
    }
}

void draw(Client& c) {
    auto& b=c.archive.browser;
    auto& hud=c.hud;
    const auto at=origin(c);
    const auto s=c.scale();
    const auto mouse=c.cursor/s-at;
    const auto box=[&](Rect r){return Rect{(at.x+r.x)*s,(at.y+r.y)*s,r.w*s,r.h*s};};
    const auto label=[&](Rect r,float size,std::string_view text,Ink ink=white,float align=0.f) {
        const float width=hud.measure(size,text);
        if(width>r.w) size*=r.w/width;
        hud.text((at.x+r.x+r.w*align)*s,(at.y+r.y+(r.h-size)*.5f)*s,size*s,text,ink,align);
    };
    const auto button=[&](Rect r,std::string_view text,bool active=false,bool disabled=false,bool modal=false) {
        const bool hot=!disabled && (modal || b.dialog==Dialog::None) && r.contains(mouse);
        hud.control(box(r),disabled?chrome::disabled:active?chrome::primary(hot):chrome::button(hot));
        label({r.x+10,r.y,r.w-20,r.h},18,text,disabled?chrome::muted:active?chrome::well:white,.5f);
    };
    hud.panel(box(frameArea));
    label({26,17,892,50},29,c.t("Saves & replays"));
    button(back,c.t("Back"));
    button(saves,c.t("Saved games"),!b.film);
    button(replays,c.t("Replays"),b.film);
    const int page=b.index/perPage;
    const int pages=std::max(1,(int(b.files.size())+perPage-1)/perPage);
    for(int i=0;i<perPage;++i) {
        const auto r=row(i);
        const int index=page*perPage+i;
        if(index>=int(b.files.size())) break;
        const auto& file=b.files[index];
        const bool selected=index==b.index;
        hud.control(box(r),selected?chrome::selected:chrome::button(b.dialog==Dialog::None && r.contains(mouse)));
        label({r.x+16,r.y+4,374,30},20,file.label);
        label({r.x+16,r.y+33,374,26},17,file.map,file.valid?chrome::hint:red);
        label({r.x+400,r.y+4,223,30},16,file.date,white,1);
        if(file.valid) label({r.x+400,r.y+33,223,26},16,elapsed(file.seconds),ice,1);
    }
    const auto* file=current(b);
    if(!file)
        label({26,150,639,428},22,c.t(b.film?"No replays yet":"No saved games yet"),dim,.5f);

    hud.recess(box({692,86,434,492}));
    if(file && file->valid) {
        Camera camera=c.camera;
        camera.turn=file->turn;
        camera.mapLimit=sectorLimit(file->compact);
        const RadarProjection radar(camera,box({705,99,408,245}));
        hud.radarImage(radar,file->arena,true);
        for(const auto& mark:file->marks) {
            const auto p=radar.project(mark.pos);
            if(!radar.contains(p)) continue;
            const float size=(mark.building?3.5f:1.55f)*s;
            hud.rect({p.x-size,p.y-size,size*2,size*2},faction(mark.color));
        }
        label({711,345,396,37},23,file->map);
        auto detail=[&](float y,const char* key,std::string_view value) {
            label({711,y,174,38},17,c.t(key),dim);
            label({897,y,210,38},18,value,chrome::hint,1);
        };
        const auto mode=file->mission==trainingMission?std::string(c.t("Training")):file->mission?
            std::string(c.t("Campaign"))+" "+std::to_string(file->mission):std::string(c.t("Skirmish"));
        detail(393,"Game mode",mode);
        detail(436,"Faction",c.t(file->doctrine==Doctrine::Union?"Union":
                                 file->doctrine==Doctrine::Caravan?"Caravan":"Standard"));
        detail(479,"Players",std::to_string(file->players));
        detail(522,b.film?"Duration":"Game time",elapsed(file->seconds));
    } else if(file) label({716,92,386,480},21,c.t("Unreadable file"),red,.5f);

    for(bool forward:{false,true}) {
        const auto r=forward?next:prev;
        const bool disabled=forward?page+1>=pages:page==0;
        button(r,{},false,disabled);
        hud.arrow(box(r),forward,disabled?chrome::muted:white);
    }
    label({176,596,182,44},19,std::to_string(page+1)+" / "+std::to_string(pages),chrome::hint);
    button(newSave,c.t("New save"),false,!hasMatch(c));
    button(removeItem,c.t("Delete"),false,!file);
    button(launch,c.t(b.film?"Watch replay":"Load game"),true,!file || !file->valid);
    if(b.message) label({26,650,1100,38},18,c.t(b.message),b.message==std::string_view("Battle saved")?ice:red);
    else label({26,650,1100,38},16,"Tab    /    "+std::string(c.t("Saves & replays"))+
               "        "+std::string(c.t("Esc"))+"    /    "+std::string(c.t("Back")),dim);
    if(b.dialog==Dialog::None) return;

    hud.controls.clear(); // Only modal controls can capture the pointer.
    hud.rect(box(frameArea),alpha(chrome::well,.8f));
    hud.panel(box({310,225,532,232}));
    const bool saving=b.dialog==Dialog::Save;
    const bool deleting=b.dialog==Dialog::ConfirmDelete;
    label({343,241,466,48},22,c.t(saving?"Save name":deleting?"Delete this file?":"Replace the current game?"));
    if(saving) {
        hud.recess(box({343,297,466,54}));
        label({357,297,438,54},20,b.name.empty()?std::string(c.t("Quick save")):b.name+"|",b.name.empty()?dim:white);
        if(b.message) label({343,349,466,22},16,c.t(b.message),red);
    } else if(file) {
        label({343,291,466,32},19,file->label);
        label({343,325,466,34},17,file->map+"    /    "+file->date,chrome::hint);
    }
    button(cancel,c.t("Cancel"),false,false,true);
    button(confirm,c.t(saving?"Save as new":deleting?"Delete":"Load game"),true,false,true);
}
} // namespace archive
