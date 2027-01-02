#include "keys.hpp"
#include "backend.hpp"
#include "convoy.hpp"
#include <algorithm>
#include <cmath>
#include "layout_ui.hpp"

namespace tc {
namespace {
constexpr const char* actions[]={"Skirmish","Workshop","Settings","Controls","Quit game","Campaign","Training","Saves & replays","Resume"};
constexpr const char* labels[]={"Language","Display mode","Graphics on restart",
                                "Ray tracing",
#ifdef __APPLE__
                                "MSAA",
#endif
                                "Min. RT scale","Shadows","Scene reflections","Frame limit","Show FPS","Interface scale","Color assist",
                                "Camera speed","Mouse speed","Edge scrolling","Particle detail",
                                "Master volume","Battle sounds","Unit voices (DE)","Radio subtitles",
                                "Interface sounds","Ambience","Music"};
constexpr const char* bindingLabels[]={"Attack-move","Stop","Select all","Center","Patrol to cursor",
    "Cycle stance","Cycle formation","Unload","Siege mode","Deploy HQ","Lay mine","Go to headquarters","Rotate left","Rotate right",
    "Pan up","Pan left","Pan down","Pan right","Brawler","Flanker","Marksman","Artillery"};
static_assert(std::size(bindingLabels)==battleKeys.size());
static_assert(std::size(labels)==optionCount);
constexpr Ink panelColor=chrome::panel;
constexpr const char* qualityNames[]={"Full detail","Balanced","Performance"};
static_assert(std::size(qualityNames)==QualityTest::count);
}
void Client::startQualityPass() {
    // Repeat the same firefight with wet surfaces. Never step or reset the
    // suspended game, and keep the original menu scene for the return trip.
    qualityScene=std::make_unique<TestScene>(battle.arena);
    qualityScene->battle.settings.weatherMode=WeatherMode::Rain;
    quality.frames=0;
    quality.elapsed=0;
    quality.restart=false;
    quality.width=int(camera.width);
    quality.height=int(camera.height);
}
void Client::qualityPresented() {
    if(!quality.running()) return;
    if(renderer) quality.observeLighting(renderer->rayTracing());
    if(quality.restart || quality.width!=int(camera.width) || quality.height!=int(camera.height)) {
        // Changes to the lighting path or the display invalidate every pass.
        quality.begin(profile.prefs);
        startQualityPass();
        return;
    }
    if(!quality.presented(QualityTest::Clock::now())) return;
    const auto& r=quality.results[quality.pass-1];
    gpuLog("Quality test: "+std::string(qualityNames[quality.pass-1])+" "+
           std::to_string(quality.width)+"x"+std::to_string(quality.height)+
           " present rate "+std::to_string(r.fps)+" fps, p90 "+std::to_string(r.p90)+" ms");
    if(quality.running()) startQualityPass();
    else {
        qualityScene.reset();
        gpuLog("Quality recommendation: "+std::string(qualityNames[quality.recommended]));
    }
}
void Client::startMission(int number) {
    if(demoEdition) return;
    if(number<1 || number>campaignCount) { goHome(false); return; }
    charts.chosenFile.clear();
    reset(convoy::missions[number-1].arena,false,convoy::rules(number));
    tc::archive::autosave(*this,true);
    audio.play(Cue::Deploy);
}
void Client::applyPreferences() {
    const auto& p=profile.prefs;
    reportFPS=p.fps;
    audio.levels(p.master,p.effects,p.interfaceLevel,p.ambience,p.music,p.voices);
}
void Client::goHome(bool keepMatch) {
    if(networked) {duel->leave();networked=keepMatch=false;}
    cancelDrag();
    tool=None; placing=Structure::Count; attackMode=false;
    mainBackground=true;
    if(!exhibition) exhibition=std::make_unique<Exhibition>(battle.arena);
    loadWorld(battle.arena);
    audio.menu(true);
    canContinue=keepMatch && battle.winner<0;
    focusMenu=canContinue?frontRows:0;
    tc::archive::updateResume(*this);
    noticeTime=0;
    previous=panel=Panel::Main;
    ambienceDelay=0;
}
void Client::showSettings() {
    cancelDrag();
    optionsReturn=panel;
    profile.prefs.fps=reportFPS;
    panel=Panel::Settings;
    focusMenu=0;
    bindingPage=false;
    bindingEdit=bindingConflict=-1;
}
int Client::frontAction(Vec2 pos) const {
    LayoutUI l(*this);
    if(quality.open()) {
        if(l.box(QualityCancel).contains(pos)) return QualityCancel;
        if(!quality.running() && l.box(QualityAccept).contains(pos)) return QualityAccept;
        return Block;
    }
    if(panel==Panel::Main) {
        for(int i=0;i<frontRows+int(canContinue || archive.savedMatch);++i)
            if(l.box(FrontBattle+i).contains(pos)) return editionLocked(FrontBattle+i)?Block:FrontBattle+i;
    } else {
        if(l.showQuality && l.box(QualityStart).contains(pos)) return QualityStart;
        if(bindingPage) {
            for(int i=0;i<bindingCount;++i)
                if(l.box(BindingFirst+i).contains(pos)) return BindingFirst+i;
        } else {
            for(int i=0;i<optionCount;i++) for(int a:{OptionLeft+i,OptionRight+i})
                if(l.box(a).contains(pos)) return a;
        }
        for(int a:{OptionsBack,OptionsReset,OptionKeys}) if(l.box(a).contains(pos)) return a;
    }
    return Block;
}
bool Client::frontActivate(int a) {
    if(a==Block || a==None || editionLocked(a)) return true;
    if(panel==Panel::Maps) {
        if(a>=DoctrineChoice && a<DoctrineChoice+setup.players) {
            auto& d=setup.doctrine[a-DoctrineChoice];
            d=Doctrine((int(d)+1)%3);
        } else if(a>SkillChoice && a<SkillChoice+setup.players) {
            auto& d=setup.difficulty[a-SkillChoice];
            d=Difficulty((int(d)+1)%int(Difficulty::Count));
        } else if(a>StyleChoice && a<StyleChoice+setup.players) {
            auto& s=setup.tactic[a-StyleChoice];
            s=Tactic((int(s)+1)%int(Tactic::Count));
        } else return false;
        audio.play(Cue::Select);
        return true;
    }
    if(panel==Panel::Settings) {
        if(quality.open()) {
            const bool applied=quality.state==QualityTest::State::Applied;
            if(a!=QualityCancel && (a!=QualityAccept || quality.running())) return true;
            if((applied && a==QualityCancel) || (!applied && a==QualityAccept)) {
                const auto before=QualitySettings::read(profile.prefs);
                (applied?quality.previous:QualityTest::presets[quality.recommended]).apply(profile.prefs);
                if(!profile.file.empty() && !profile.write()) {
                    before.apply(profile.prefs);
                    commandMessage("Cannot save settings",true);
                    return true;
                }
            }
            if(!applied && a==QualityAccept) quality.state=QualityTest::State::Applied;
            else {
                qualityScene.reset();
                quality={};
            }
            noticeTime=0;
            audio.play(Cue::Select);
            return true;
        }
        if(a==QualityStart && mainBackground && !networked && !bindingPage && exhibition) {
            quality.begin(profile.prefs);
            startQualityPass();
            noticeTime=0;
            return true;
        }
        if(a==OptionKeys) {
            bindingPage=!bindingPage;
            noticeTime=0;
            bindingEdit=bindingConflict=-1;
            focusMenu=0;
            audio.play(Cue::Select);
            return true;
        }
        if(bindingPage && a>=BindingFirst && a<BindingFirst+bindingCount) {
            focusMenu=bindingEdit=a-BindingFirst;
            noticeTime=0;
            bindingConflict=-1;
            audio.play(Cue::Select);
            return true;
        }
        if(a==OptionsBack) {
            bindingEdit=bindingConflict=-1;
            bindingPage=false;
            panel=optionsReturn;
            focusMenu=2;
            audio.play(Cue::Order);
            return true;
        }
        auto& p=profile.prefs;
        const int change=a>=OptionRight?1:-1;
        if(a==OptionsReset) {
            if(bindingPage) p.keys=battleKeys;
            else p=Preferences{};
            bindingEdit=bindingConflict=-1;
        }
        else if((a>=OptionLeft && a<OptionLeft+optionCount) || (a>=OptionRight && a<OptionRight+optionCount)) {
            focusMenu=a-(a>=OptionRight?OptionRight:OptionLeft);
            auto adjust=[&](int& v,int low=0,int high=100) {v=std::clamp(v+10*change,low,high);};
            switch(focusMenu) {
            case OptLanguage: profile.language=Language((int(profile.language)+int(Language::Count)+change)%int(Language::Count));break;
            case OptDisplay: p.fullscreen=!p.fullscreen;break;
            case OptGraphics: p.graphics=(p.graphics+graphicsCount+change)%graphicsCount;break;
#ifdef __APPLE__
            case OptRays: p.rayQuality=(p.rayQuality+3+change)%3;break;
            case OptMSAA: p.msaa=!p.msaa;break;
#else
            case OptRays: p.rt=!p.rt;break;
#endif
            case OptMinimum: adjust(p.minimumScale,40,100);break;
            case OptShadows: p.shadows=!p.shadows;break;
            case OptReflections: p.reflections=!p.reflections;break;
            case OptLimit: {
                constexpr int n=int(std::size(frameLimits));
                const auto i=std::find(frameLimits,frameLimits+n,p.fpsLimit)-frameLimits;
                p.fpsLimit=frameLimits[(i+n+change)%n];
                break;
            }
            case OptFPS: p.fps=!p.fps;break;
            case OptScale: adjust(p.uiScale,80,110);break;
            case OptAssist: p.colorAssist=!p.colorAssist;break;
            case OptEdge: p.edgePan=!p.edgePan;break;
            case OptDetail: p.fullEffects=!p.fullEffects;break;
            case OptSubtitles: p.subtitles=!p.subtitles;break;
            case OptPan: adjust(p.panSpeed,50,180);break;
            case OptMouse: adjust(p.mouseSpeed,50,300);break;
            case OptMaster: adjust(p.master);break;
            case OptBattle: adjust(p.effects);break;
            case OptVoices: adjust(p.voices);break;
            case OptInterface: adjust(p.interfaceLevel);break;
            case OptAmbience: adjust(p.ambience);break;
            case OptMusic: adjust(p.music);break;
            }
        } else return false;
        applyPreferences();
        if(!profile.file.empty() && !profile.write()) commandMessage("Cannot save settings",true);
        audio.play(focusMenu==OptBattle?Cue::Gun:focusMenu==OptAmbience?Cue::Wind:Cue::Select);
        return true;
    }
    if(a==ReturnHome) {goHome(panel==Panel::Pause);return true;}
    if(a==OpenSettings) {showSettings();return true;}
    if(a==FrontArchive && !networked && !archive.playing) {tc::archive::open(*this);return true;}
    if(panel!=Panel::Main) return false;
    audio.play(Cue::Order);
    switch(a) {
    case FrontBattle:togglePanel(Panel::Maps);break;
    case FrontCampaign:startMission(profile.campaign);break;
    case FrontTraining:startTraining();break;
    case FrontSettings:showSettings();break;
    case FrontHelp:togglePanel(Panel::Help);break;
    case FrontQuit:quit=true;break;
    case FrontWorkshop:openWorkshop();break;
    case FrontResume:
        if(canContinue) {
            mainBackground=canContinue=false;
            audio.menu(false);
            exhibition.reset(); menuTrails.clear(); menuOrigins.clear();
            loadWorld(battle.ground());
            panel=previous=Panel::None;
            ambienceDelay=0;
        } else tc::archive::continueLatest(*this);
        break;
    }
    return true;
}
std::string Client::bindingHint(std::string_view text) const {
    std::string result(t(text));
    if(text=="WASD") {
        for(auto& ch:result) ch=profile.prefs.keyFor(ch);
    } else for(std::size_t n=0;n<result.size();++n) {
        // Translations preserve shortcut letters as separate tokens.
        if((!n || result[n-1]==' ') && (n+1==result.size() || result[n+1]==' '))
            result[n]=profile.prefs.keyFor(result[n]);
    }
    return result;
}
bool Client::bindingKey(int k) {
    if(k==VK_ESCAPE) {
        if(bindingEdit>=0) bindingEdit=bindingConflict=-1;
        else frontActivate(OptionKeys);
        return true;
    }
    if(bindingEdit<0) {
        if(k==VK_RETURN || k==VK_SPACE) return frontActivate(BindingFirst+focusMenu);
        if(k==VK_TAB) return frontActivate(OptionKeys);
        if(k==VK_UP || k==VK_DOWN) focusMenu=(focusMenu+bindingCount+(k==VK_UP?-1:1))%bindingCount;
        if(k==VK_LEFT || k==VK_RIGHT) focusMenu=(focusMenu+11)%bindingCount;
        return true;
    }
    auto& keys=profile.prefs.keys;
    if(bindingConflict>=0 && k==VK_RETURN) std::swap(keys[bindingEdit],keys[bindingConflict]);
    else {
        bindingConflict=-1;
        if(k<'A' || k>'Z' || k=='M') {
            commandMessage("Use a letter other than M",true);
            return true;
        }
        const auto i=keys.find(char(k));
        if(i!=keys.npos && int(i)!=bindingEdit) {
            bindingConflict=int(i);
            audio.play(Cue::Invalid);
            return true;
        }
        keys[bindingEdit]=char(k);
    }
    bindingEdit=bindingConflict=-1;
    noticeTime=0;
    if(!profile.file.empty() && !profile.write()) commandMessage("Cannot save settings",true);
    audio.play(Cue::Select);
    return true;
}
bool Client::frontKey(int k) {
    if(panel!=Panel::Main && panel!=Panel::Settings) return false;
    if(panel==Panel::Settings && bindingPage) return bindingKey(k);
    if(k=='M') { audio.mute(muted=!muted);return true; }
    if(panel==Panel::Settings) {
        if(quality.open()) {
            if(k==VK_ESCAPE) frontActivate(QualityCancel);
            else if(k==VK_RETURN && !quality.running()) frontActivate(QualityAccept);
        }
        else if(k=='P' && mainBackground) frontActivate(QualityStart);
        else if(k==VK_TAB) frontActivate(OptionKeys);
        else if(k==VK_ESCAPE || k==VK_RETURN) frontActivate(OptionsBack);
        else if(k==VK_UP || k==VK_DOWN) focusMenu=(focusMenu+(k==VK_UP?optionCount-1:1))%optionCount;
        else if(k==VK_LEFT || k==VK_RIGHT) frontActivate((k==VK_LEFT?OptionLeft:OptionRight)+focusMenu);
        return true;
    }
    const int count=frontRows+int(canContinue || archive.savedMatch);
    switch(k) {
    case VK_UP:case VK_DOWN:{
        int i=int(std::find(menuOrder,menuOrder+count,FrontBattle+focusMenu)-menuOrder);
        do {i=(i+(k==VK_UP?count-1:1))%count;} while(editionLocked(menuOrder[i]));
        focusMenu=menuOrder[i]-FrontBattle;
        audio.play(Cue::Select);
        break;
    }
    case VK_RETURN:case VK_SPACE:frontActivate(FrontBattle+focusMenu);break;
    case VK_F1:frontActivate(FrontHelp);break;
    case 'C':frontActivate(FrontCampaign);break;
    case 'T':frontActivate(FrontTraining);break;
    case VK_F2:frontActivate(FrontBattle);break;
    case VK_F4:frontActivate(FrontWorkshop);break;
    case VK_F6:togglePanel(Panel::Languages);break;
    case VK_ESCAPE:if(canContinue) frontActivate(FrontResume);break;
    }
    return true;
}

void Client::drawFront() {
    const LayoutUI ui(*this);
    const float s=ui.s,w=ui.w,h=ui.h,x=w/2,y=h/2;
    const auto box=[&](Rect r,Ink c){hud.rect(ui.px(r),c);};
    const auto control=[&](Rect r,Ink c){hud.control(ui.px(r),c);};
    const auto fit=[&](Rect r,float size,std::string_view str,Ink c,float align=0.f,float track=0.f) {
        const float width=hud.measure(size,str,true,track);
        if(width>r.w) size*=r.w/width;
        hud.text((r.x+align*r.w)*s,(r.y+.5f*(r.h-size))*s,size*s,str,c,align,true,track*s);
    };
    const int hover=action(cursor);
    const auto edge=[&](Vec2 a,Vec2 b,float thick,Ink c){hud.line(a*s,b*s,thick*s,c);};
    if(panel==Panel::Settings && quality.open()) {
        const auto button=[&](int a,const char* key) {
            const auto r=ui.box(a);
            const bool primary=a==QualityAccept;
            control(r,primary?chrome::primary(hover==a):chrome::button(hover==a));
            fit({r.x+10,r.y,r.w-20,r.h},18,t(key),primary?panelColor:white,.5f);
        };
        if(quality.running()) {
            hud.panel(ui.px({x-352,14,704,75}));
            fit({x-330,23,245,34},20,t("Graphics test"),white);
            fit({x-85,23,225,34},18,std::string(t(qualityNames[quality.pass]))+"   "+
                std::to_string(quality.progress())+"%",ice,1);
            box({x-330,65,470,5},chrome::well);
            box({x-330,65,4.7f*quality.progress(),5},ice);
            button(QualityCancel,"Cancel");
            return;
        }
        box({0,0,w,h},rgb(0x080b0d,135));
        hud.panel(ui.px({x-355,y-231,710,462}));
        box({x-355,y-231,710,65},chrome::well);
        const bool applied=quality.state==QualityTest::State::Applied;
        const int chosen=quality.recommended;
        const auto& best=quality.results[chosen];
        const auto& preset=QualityTest::presets[chosen];
        fit({x-325,y-222,395,46},26,t(applied?"Settings applied":"Graphics test"),white);
        fit({x+74,y-222,251,46},17,std::to_string(quality.width)+" x "+std::to_string(quality.height)+
            "    /    "+std::to_string(quality.target)+" FPS",chrome::hint,1);
        fit({x+74,y-160,90,35},16,"FPS",dim,1);
        fit({x+179,y-160,132,35},16,"P90  /  ms",dim,1);
        for(int i=0;i<QualityTest::count;i++) {
            const float top=y-122+43.f*i;
            const auto& r=quality.results[i];
            const auto decimals=[](double n) {
                const auto v=int(std::lround(n*10));
                return std::to_string(v/10)+"."+std::to_string(v%10);
            };
            const auto ink=i==chosen?ice:white;
            box({x-325,top,650,40},i==chosen?chrome::selected:chrome::disabled);
            fit({x-312,top,190,40},18,t(qualityNames[i]),ink);
            if(i==chosen) fit({x-117,top,183,40},16,t("Recommended"),ice);
            fit({x+74,top,90,40},18,decimals(r.fps),ink,1);
            fit({x+179,top,132,40},18,decimals(r.p90),ink,1);
        }
        const auto status=[&](const char* key,bool on) {
            return std::string(t(key))+"  "+std::string(t(on?"On":"Off"));
        };
        fit({x-325,y+20,650,34},17,status("Shadows",preset.shadows)+"     /     "+
            status("Scene reflections",preset.reflections),white);
        fit({x-325,y+52,650,34},17,std::string(t("Particle detail"))+"  "+
            std::string(t(preset.effects?"Full detail":"Reduced")),white);
        if(noticeTime>0) fit({x-325,y+98,650,39},17,t(notice),red);
        else if(!QualityTest::meets(best,quality.target))
            fit({x-325,y+98,650,39},17,t("Below target even at the best tested speed"),ice);
        else if(renderer) fit({x-325,y+98,650,39},16,renderer->gpuName(),chrome::hint);
        button(QualityCancel,applied?"Undo":"Cancel");
        button(QualityAccept,applied?"Back":"Apply");
        return;
    }
    if(panel==Panel::Main) {
        // Leave the battle visible between the freestanding controls.
        const float titleWidth=std::min(w*.49f,h*.69f);
        const float top=std::min(h*.052f,64.f);
        hud.wordmark(ui.px({x-titleWidth*.5f,top,titleWidth,titleWidth*196/620}));
        const std::string_view shortcut[]={"F2","F4","","F1","","C","T","",canContinue?t("Esc"):""};
        for(int i=0;i<frontRows+int(ui.resume);++i) {
            const int a=FrontBattle+i;
            const auto r=ui.box(a);
            const bool locked=editionLocked(a);
            const bool hot=!locked && i==focusMenu;
            const Ink amber=rgb(0xffc364);
            box({r.x+1,r.y+2,r.w,r.h},rgb(0x040505,116));
            hud.control(ui.px(r),locked?chrome::disabled:chrome::button(hot));
            const float cy=r.y+r.h*.5f-1;
            const Ink text=locked?chrome::muted:hot?rgb(0xffe6af):white;
            const auto name=t(a==FrontResume && !canContinue?"Continue":actions[i]);
            fit({r.x+21,r.y+1,r.w-124,r.h},22,name,rgb(0x040608));
            fit({r.x+20,r.y,r.w-124,r.h},22,name,text);
            if(locked) ui.drawPadlock(hud,{r.x+r.w-29,cy},chrome::muted,chrome::disabled);
            else {
                fit({r.x+r.w-104,r.y-1,52,r.h},15,shortcut[i],hot?amber:rgb(0xb8c3c6),1);
                const float end=r.x+r.w-26;
                edge({end-13,cy-14},{end-13,cy+14},1,rgb(0x080a0b));
                edge({end-12,cy-14},{end-12,cy+14},1,rgb(0x849095,141));
                for(float dy:{-7.f,7.f}) edge({end-3,cy+dy},{end+4,cy},3,hot?amber:rgb(0xe4aa5b));
            }
        }
        const float footer=ui.menuTop()+60*(frontRows+int(ui.resume))+6;
        const auto edition=demoEdition?std::string(t("Demo"))+"   /   ":"";
        hud.outlinedText((ui.menuLeft()+5)*s,footer*s,15*s,
            edition+"0.15.0   /   "+std::string(languageName(profile.language)),white,true,1.5f*s);
        if(muted) hud.outlinedText((ui.menuLeft()+209)*s,footer*s,15*s,t("Audio muted"),ice,true,1.5f*s);
        if(noticeTime>0) hud.outlinedText(ui.menuLeft()*s,(footer+23)*s,16*s,t(notice),white,true,1.5f*s);
        if((reportFPS || software) && renderer && fps>0) {
            hud.panel(ui.px({w-536,h-52,520,36}));
            fit({w-524,h-52,492,36},17,renderer->gpuName()+"    "+std::to_string(int(fps))+" FPS",white,1);
        }
    } else if(panel==Panel::Settings) {
        box({0,0,w,h},rgb(0x080b0d,135));
        const Rect panelBox{x-549,y-365,1098,730};
        hud.panel(ui.px(panelBox));
        hud.recess(ui.px({x-549,y-365,1098,74}));
        hud.masthead(Vec2{x-514,y-346}*s,s*.45f,ice);
        fit({x-401,y-353,248,50},30,t(bindingPage?"Battle keys":"Settings"),white);
        const auto& p=profile.prefs;
        const auto hint=[&]() -> std::string {
            if(bindingConflict>=0) return std::string(t(bindingLabels[bindingConflict]))+"   /   "+std::string(t("Key in use. Enter swaps keys."));
            if(noticeTime>0) return std::string(t(notice));
            if(bindingEdit>=0) return std::string(t("Press a letter or Esc to cancel"));
            if(bindingPage) return std::string(t("Select an action, then press a letter"));
            if(muted) return std::string(t("Audio muted"));
            if(renderer) return renderer->gpuName();
            return {};
        };
        fit({x-142,y-353,656,50},16,hint(),bindingConflict>=0?red:chrome::hint,1);
        for(int j=0;j<2;j++) {
            const float left=j?x+22:x-514;
            const auto group=bindingPage?(j?"Camera and production":"Unit orders"):(j?"Controls and sound":"Graphics");
            fit({left,y-283,486,39},21,t(group),white);
        }
        if(bindingPage) {
            for(int i=0;i<bindingCount;++i) {
                const Rect r=ui.box(BindingFirst+i);
                const bool capture=bindingEdit==i;
                const bool hot=focusMenu==i;
                control(r,hot?chrome::selected:chrome::button(hover==BindingFirst+i));
                fit({r.x+14,r.y,390,r.h},18,t(bindingLabels[i]),white);
                box({r.x+408,r.y,84,r.h},capture?chrome::primary(false):chrome::well);
                fit({r.x+410,r.y,80,r.h},19,capture?"...":std::string(1,p.keys[i]),
                    capture?panelColor:bindingConflict==i?red:ice,.5f);
            }
        } else {
            const auto yes=[&](bool v){return std::string(t(v?"On":"Off"));};
            const auto pc=[](int v){return std::to_string(v)+"%";};
            const std::string values[]={languageName(profile.language),std::string(t(p.fullscreen?"Fullscreen":"Windowed")),
                p.graphics?graphicsNames[p.graphics]:std::string(t("Automatic")),
#ifdef __APPLE__
                std::string(t(p.rayQuality==2?"Full resolution":p.rayQuality==1?"Adaptive":"Off")),yes(p.msaa),
#else
                yes(p.rt),
#endif
                pc(p.minimumScale),yes(p.shadows),yes(p.reflections),p.fpsLimit?std::to_string(p.fpsLimit)+" FPS":std::string(t("Unlimited")),
                yes(p.fps),pc(p.uiScale),yes(p.colorAssist),pc(p.panSpeed),pc(p.mouseSpeed),yes(p.edgePan),
                std::string(t(p.fullEffects?"Full detail":"Reduced")),pc(p.master),pc(p.effects),pc(p.voices),
                yes(p.subtitles),pc(p.interfaceLevel),pc(p.ambience),pc(p.music)};
            static_assert(std::size(values)==optionCount);
            for(int i=0;i<optionCount;i++) {
                Rect r=ui.box(OptionLeft+i);
                const bool hot=focusMenu==i;
                const auto ink=hot?white:ice;
                const float ox=r.x-216;
                hud.recess(ui.px({ox,r.y,492,42}),hot?chrome::selected:chrome::well);
                fit({ox+12,r.y,195,42},17,t(labels[i]),ink);
                fit({r.x+44,r.y,188,42},18,values[i],white,.5f);
                for(int j:{OptionLeft+i,OptionRight+i}) {
                    auto k=ui.box(j);
                    control(k,chrome::button(j==hover));
                    Vec2 p1{k.x+20,k.y+21};
                    for(float delta:{-6.f,6.f}) edge(p1+Vec2{j<OptionRight?-4.f:4.f,0},
                        p1+Vec2{j<OptionRight?3.f:-3.f,delta},2,j==hover || hot?white:dim);
                }
            }
#ifndef __APPLE__
            fit({x-512,y+242,490,40},16,t("Restart to apply graphics changes"),chrome::hint);
#endif
        }
        box({x-514,y+288,1028,1},rgb(0x41474b));
        for(int a:{OptionsReset,OptionKeys,QualityStart,OptionsBack}) {
            if(a==QualityStart && !ui.showQuality) continue;
            Rect r=ui.box(a);
            const bool done=a==OptionsBack;
            control(r,done?chrome::primary(hover==a):chrome::button(hover==a));
            const auto label=done?"Back":a==QualityStart?"Graphics test":a==OptionsReset?"Restore defaults":bindingPage?"Settings":"Battle keys";
            fit({r.x+8,r.y,r.w-16,r.h},18,t(label),done?panelColor:white,.5f);
        }
    }
}
} // namespace tc
