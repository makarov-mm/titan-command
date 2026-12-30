#include "keys.hpp"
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
                                "Shadows","Scene reflections","Frame limit","Show FPS","Interface scale","Color assist",
                                "Camera speed","Mouse speed","Edge scrolling","Particle detail",
                                "Master volume","Battle sounds","Unit voices (DE)","Radio subtitles",
                                "Interface sounds","Ambience","Music"};
constexpr const char* bindingLabels[]={"Attack-move","Stop","Select all","Center","Patrol to cursor",
    "Cycle stance","Cycle formation","Unload","Siege mode","Deploy HQ","Lay mine","Go to headquarters","Rotate left","Rotate right",
    "Pan up","Pan left","Pan down","Pan right","Brawler","Flanker","Marksman","Artillery"};
static_assert(std::size(bindingLabels)==battleKeys.size());
static_assert(std::size(labels)==optionCount);
constexpr Ink panelColor=chrome::panel;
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
    if(panel==Panel::Main) {
        for(int i=0;i<frontRows+int(canContinue || archive.savedMatch);++i)
            if(l.box(FrontBattle+i).contains(pos)) return editionLocked(FrontBattle+i)?Block:FrontBattle+i;
    } else {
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
        if(k==VK_TAB) frontActivate(OptionKeys);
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
    const auto fit=[&](Rect r,float size,std::string_view str,Ink c,float align=0.f,float track=0.f) {
        const float width=hud.measure(size,str,true,track);
        if(width>r.w) size*=r.w/width;
        hud.text((r.x+align*r.w)*s,(r.y+.5f*(r.h-size))*s,size*s,str,c,align,true,track*s);
    };
    const int hover=action(cursor);
    const auto edge=[&](Vec2 a,Vec2 b,float thick,Ink c){hud.line(a*s,b*s,thick*s,c);};
    if(panel==Panel::Main) {
        const float left=ui.box(FrontBattle).x;
        box({0,0,w,h},rgb(0x0a0d10,23));
        box({0,0,left+409,h},rgb(0x0d1318,214));
        // The title is a stencil. Its diagonal cuts follow the armor seams.
        const float top=y-326;
        const auto stencil=[&](Ink ink,float off) {
            auto bar=[&](float a,float b,float width,float height) {
                box({left+5+a,top+b+off,width,height},ink);
            };
            for(float pos:{0.f,110.f}) {
                bar(pos,0,67,17);bar(pos+24,17,19,64);
            }
            bar(78,0,19,81);
            auto slash=[&](Vec2 a,Vec2 b,float width) {
                Vec2 p{left+5,top+off};
                hud.tri((p+a)*s,(p+b)*s,(p+a+Vec2{width,0})*s,ink);
                hud.tri((p+b)*s,(p+b+Vec2{width,0})*s,(p+a+Vec2{width,0})*s,ink);
            };
            slash({199,0},{166,81},21);
            slash({207,0},{240,81},21);
            bar(192,51,43,14);
            bar(271,0,18,81);bar(335,0,18,81);
            slash({272,0},{331,81},21);
        };
        stencil(rgb(0x3d4449),3);
        stencil(white,0);
        // The middle T is the front plate of a walker. Cut the visor and
        // attachment slots into the letter so the mark reads at 720p too.
        const auto notch=[&](float a,float b,float width,float height,Ink ink=panelColor) {
            box({left+5+a,top+b,width,height},ink);
        };
        notch(122,7,43,5);
        notch(126,8,35,3,ice);
        notch(142,7,3,5);
        notch(133,23,21,4);
        notch(142,27,3,54);
        for(float offset:{0.f,7.f,14.f}) notch(77,47+offset,21,2);
        notch(1,7,16,3);
        notch(50,7,16,3);
        notch(270,17,20,3);
        notch(334,61,20,3);
        notch(192,56,43,3);
        fit({left+6,top+93,355,40},31,"COMMAND",ice,0,34.f);
        const int active=hover>=FrontBattle && hover<=FrontResume?hover:FrontBattle+focusMenu;
        for(int i=0;i<frontRows+int(canContinue || archive.savedMatch);++i) {
            const int a=FrontBattle+i;
            auto r=ui.box(a);
            const bool locked=editionLocked(a);
            const bool hot=!locked && a==active;
            const Ink fill=locked?chrome::disabled:hot?chrome::primary(false):chrome::button(false);
            box(r,fill);
            const Ink stroke=locked?chrome::muted:hot?panelColor:ice;
            auto ox=r.x+32,oy=r.y+r.h*.5f;
            auto line=[&](float x1,float y1,float x2,float y2){edge({ox+x1,oy+y1},{ox+x2,oy+y2},2.4f,stroke);};
            if(i==0) {
                for(float step:{-5.f,2.f}) {line(-11,step+6,0,step);line(0,step,11,step+6);}
            } else if(i==1) {
                hud.ring(Vec2{ox,oy}*s,8*s,3*s,stroke);
                for(int t=0;t<8;t++) {
                    const float u=t*kPi<float>*.25f;
                    line(8*std::sin(u),8*std::cos(u),12*std::sin(u),12*std::cos(u));
                }
                hud.circle(Vec2{ox,oy}*s,2.7f*s,stroke);
            } else if(i==2) {
                for(int k=-1;k<=1;k++) {
                    float d=k?5.f:-4.f;
                    line(-12,k*8.f,12,k*8.f);line(d,k*8.f-3,d,k*8.f+3);
                }
            } else if(i==3) {
                hud.outline(ui.px({ox-12,oy-9,24,18}),stroke,2*s);
                for(int k=-1;k<=1;k++)line(k*6.f-1, -3,k*6.f+1,-3);
                line(-6,3,6,3);
            } else if(i==4) {
                hud.ring(Vec2{ox,oy+1}*s,9*s,2.6f*s,stroke);
                box({ox-5,oy-11,10,8},fill);
                line(0,-12,0,1);
            } else if(a==FrontTraining) {
                for(float dx:{-1.f,1.f}) {
                    line(0,-6,dx*12,-10);line(dx*12,-10,dx*12,6);line(dx*12,6,0,10);
                }
                line(0,-6,0,10);
            } else if(a==FrontArchive) {
                hud.outline(ui.px({ox-10,oy-5,20,15}),stroke,2*s);
                hud.outline(ui.px({ox-12,oy-10,24,5}),stroke,2*s);
                line(-4,0,4,0);
            } else hud.tri({(ox-6)*s,(oy-10)*s},{(ox+10)*s,oy*s},{(ox-6)*s,(oy+10)*s},stroke);
            fit({r.x+68,r.y-1,r.w-134,r.h},22,t(a==FrontResume && !canContinue?"Continue":actions[i]),locked?chrome::muted:hot?panelColor:white);
            const std::string_view shortcut[]={"F2","F4","","F1","","C","T","",canContinue?t("Esc"):""};
            if(locked) ui.drawPadlock(hud,{r.x+r.w-28,oy},chrome::muted);
            else fit({r.x+r.w-73,r.y,52,r.h},14,shortcut[i],hot?panelColor:dim,1);
        }
        const auto edition=demoEdition?std::string(t("Demo"))+"     /     ":"";
        fit({left,h-66,muted?282.f:400.f,32},14,edition+"0.15.0     /     "+std::string(languageName(profile.language)),dim,0,1);
        if(noticeTime>0) fit({left,y+284,399,36},18,t(notice),ice);
        if((reportFPS || software) && renderer && fps>0) {
            box({w-536,16,520,36},panelColor);
            fit({w-524,16,492,36},17,renderer->gpuName()+"    "+std::to_string(int(fps))+" FPS",white,1);
        }
        if(muted) fit({left+285,h-66,188,32},15,t("Audio muted"),chrome::hint,1);
    } else if(panel==Panel::Settings) {
        box({0,0,w,h},rgb(0x080b0d,135));
        const Rect panelBox{x-549,y-365,1098,730};
        box(panelBox,panelColor);
        hud.outline(ui.px(panelBox),chrome::border,s);
        fit({x-514,y-350,370,50},31,t(bindingPage?"Battle keys":"Settings"),white);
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
        fit({x-142,y-350,656,50},16,hint(),bindingConflict>=0?red:chrome::hint,1);
        for(int j=0;j<2;j++) {
            const float left=j?x+22:x-514;
            const auto group=bindingPage?(j?"Camera and production":"Unit orders"):(j?"Controls and sound":"Graphics");
            fit({left,y-288,486,28},17,t(group),ice,0,1);
            box({left,y-249,492,1},rgb(0x51575b));
        }
        if(bindingPage) {
            for(int i=0;i<bindingCount;++i) {
                const Rect r=ui.box(BindingFirst+i);
                const bool capture=bindingEdit==i;
                const bool hot=hover==BindingFirst+i || focusMenu==i;
                box(r,chrome::button(hot));
                fit({r.x+14,r.y,390,r.h},18,t(bindingLabels[i]),capture?ice:white);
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
                std::string(t(p.rayQuality==2?"Full resolution":p.rayQuality==1?"Balanced":"Off")),yes(p.msaa),
#else
                yes(p.rt),
#endif
                yes(p.shadows),yes(p.reflections),p.fpsLimit?std::to_string(p.fpsLimit)+" FPS":std::string(t("Unlimited")),
                yes(p.fps),pc(p.uiScale),yes(p.colorAssist),pc(p.panSpeed),pc(p.mouseSpeed),yes(p.edgePan),
                std::string(t(p.fullEffects?"Full detail":"Reduced")),pc(p.master),pc(p.effects),pc(p.voices),
                yes(p.subtitles),pc(p.interfaceLevel),pc(p.ambience),pc(p.music)};
            static_assert(std::size(values)==optionCount);
            for(int i=0;i<optionCount;i++) {
                Rect r=ui.box(OptionLeft+i);
                const bool hot=hover==OptionLeft+i || hover==OptionRight+i || focusMenu==i;
                const auto ink=hot?ice:white;
                const float ox=r.x-216;
                box({ox,r.y,492,42},hot?rgb(0x253039):rgb(0x171f25));
                fit({ox+12,r.y,195,42},17,t(labels[i]),ink);
                fit({r.x+44,r.y,188,42},18,values[i],white,.5f);
                for(int j:{OptionLeft+i,OptionRight+i}) {
                    auto k=ui.box(j);
                    box(k,chrome::button(j==hover));
                    Vec2 p1{k.x+20,k.y+21};
                    for(float delta:{-6.f,6.f}) edge(p1+Vec2{j<OptionRight?-4.f:4.f,0},
                        p1+Vec2{j<OptionRight?3.f:-3.f,delta},2,j==hover?white:ice);
                }
            }
#ifndef __APPLE__
            fit({x-512,y+238,490,40},16,t("Restart to apply graphics changes"),chrome::hint);
#endif
        }
        box({x-514,y+288,1028,1},rgb(0x41474b));
        for(int a:{OptionsReset,OptionKeys,OptionsBack}) {
            Rect r=ui.box(a);
            const bool done=a==OptionsBack;
            box(r,done?chrome::primary(hover==a):chrome::button(hover==a));
            const auto label=done?"Back":a==OptionsReset?"Restore defaults":bindingPage?"Settings":"Battle keys";
            fit({r.x+8,r.y,r.w-16,r.h},18,t(label),done?panelColor:white,.5f);
        }
    }
}
} // namespace tc
