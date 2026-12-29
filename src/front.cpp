#include "keys.hpp"
#include <algorithm>
#include <cmath>
#include "layout_ui.hpp"

namespace tc {
namespace {
constexpr const char* actions[]={"Skirmish","Workshop","Settings","Controls","Quit game","Campaign","Resume"};
constexpr const char* labels[]={"Language","Display mode","Graphics on restart",
                                "Ray tracing",
#ifdef __APPLE__
                                "MSAA",
#endif
                                "Show FPS",
                                "Camera speed","Mouse speed","Master volume","Battle sounds","Unit voices (DE)",
                                "Interface sounds","Ambience","Music"};
static_assert(std::size(labels)==optionCount);
constexpr Ink panelColor=chrome::panel;
}
void Client::startMission(int number) {
    if(number<1 || number>3) { goHome(false); return; }
    Skirmish config=preset(number==3?3:2);
    config.mission=number;
    config.night=number==2;
    config.difficulty[1]=number==1?Difficulty::Easy:Difficulty::Normal;
    config.doctrine[0]=number==2?Doctrine::Caravan:Doctrine::Union;
    config.doctrine[1]=number==2?Doctrine::Union:Doctrine::Caravan;
    if(number==3) {
        config.alliance[2]=1;
        config.difficulty[2]=Difficulty::Easy;
        config.tactic[2]=Tactic::Fortress;
        config.victory=VictoryRule::Headquarters;
    }
    charts.chosenFile.clear();
    reset(number==1?Arena::Pier:number==2?Arena::Polar:Arena::Canyon,false,config);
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
    audio.menu(true);
    canContinue=keepMatch && battle.winner<0;
    focusMenu=canContinue?6:0;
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
}
int Client::frontAction(Vec2 pos) const {
    LayoutUI l(*this);
    if(panel==Panel::Main) {
        for(int i=0;i<6+int(canContinue);++i)
            if(l.box(FrontBattle+i).contains(pos)) return FrontBattle+i;
    } else {
        for(int i=0;i<optionCount;i++) for(int a:{OptionLeft+i,OptionRight+i})
            if(l.box(a).contains(pos)) return a;
        for(int a:{OptionsBack,OptionsReset}) if(l.box(a).contains(pos)) return a;
    }
    return Block;
}
bool Client::frontActivate(int a) {
    if(a==Block || a==None) return true;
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
        if(a==OptionsBack) {
            panel=optionsReturn;
            focusMenu=2;
            audio.play(Cue::Order);
            return true;
        }
        auto& p=profile.prefs;
        const int change=a>=OptionRight?1:-1;
        if(a==OptionsReset) p=Preferences{};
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
            case OptFPS: p.fps=!p.fps;break;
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
    if(panel!=Panel::Main) return false;
    audio.play(Cue::Order);
    switch(a) {
    case FrontBattle:togglePanel(Panel::Maps);break;
    case FrontCampaign:startMission(1);break;
    case FrontSettings:showSettings();break;
    case FrontHelp:togglePanel(Panel::Help);break;
    case FrontQuit:quit=true;break;
    case FrontWorkshop:openWorkshop();break;
    case FrontResume:
        if(canContinue) {
            mainBackground=canContinue=false;
            audio.menu(false);
            exhibition.reset(); menuTrails.clear(); menuOrigins.clear();
            panel=previous=Panel::None;
            ambienceDelay=0;
        }
        break;
    }
    return true;
}
bool Client::frontKey(int k) {
    if(panel!=Panel::Main && panel!=Panel::Settings) return false;
    if(k=='M') { audio.mute(muted=!muted);return true; }
    if(panel==Panel::Settings) {
        if(k==VK_ESCAPE || k==VK_RETURN) frontActivate(OptionsBack);
        else if(k==VK_UP || k==VK_DOWN) focusMenu=(focusMenu+(k==VK_UP?optionCount-1:1))%optionCount;
        else if(k==VK_LEFT || k==VK_RIGHT) frontActivate((k==VK_LEFT?OptionLeft:OptionRight)+focusMenu);
        return true;
    }
    const int count=canContinue?7:6;
    switch(k) {
    case VK_UP:case VK_DOWN:{
        constexpr int sequence[]={0,5,1,2,3,4,6};
        const auto i=std::find(sequence,sequence+count,focusMenu)-sequence;
        focusMenu=sequence[(i+(k==VK_UP?count-1:1))%count];
        audio.play(Cue::Select);
        break;
    }
    case VK_RETURN:case VK_SPACE:frontActivate(FrontBattle+focusMenu);break;
    case VK_F1:frontActivate(FrontHelp);break;
    case 'C':frontActivate(FrontCampaign);break;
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
        const float top=y-282;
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
        fit({left+6,top+93,355,40},31,"COMMAND",ice,0,34.f);
        const int active=hover>=FrontBattle && hover<=FrontResume?hover:FrontBattle+focusMenu;
        for(int i=0;i<6+int(canContinue);++i) {
            const int a=FrontBattle+i;
            auto r=ui.box(a);
            const bool hot=a==active;
            const Ink fill=hot?chrome::primary(false):chrome::button(false);
            box(r,fill);
            const Ink stroke=hot?panelColor:ice;
            auto ox=r.x+32,oy=r.y+27;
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
            } else hud.tri({(ox-6)*s,(oy-10)*s},{(ox+10)*s,oy*s},{(ox-6)*s,(oy+10)*s},stroke);
            fit({r.x+68,r.y-1,r.w-134,r.h},22,t(actions[i]),hot?panelColor:white);
            const char* shortcut[]={"F2","F4","","F1","","C","Esc"};
            fit({r.x+r.w-73,r.y,52,r.h},14,shortcut[i],hot?panelColor:dim,1);
        }
        fit({left,h-66,400,32},14,"0.13.1     /     "+std::string(languageName(profile.language)),dim,0,1);
        if(noticeTime>0) fit({left,y+294,415,36},18,t(notice),ice);
        if((reportFPS || software) && renderer && fps>0) {
            box({w-536,16,520,36},panelColor);
            fit({w-524,16,492,36},17,renderer->gpuName()+"    "+std::to_string(int(fps))+" FPS",white,1);
        }
        if(muted) fit({left+285,h-66,188,32},15,t("Audio muted"),chrome::hint,1);
    } else if(panel==Panel::Settings) {
        box({0,0,w,h},rgb(0x080b0d,135));
        box({x-549,y-302,1098,608},panelColor);
        hud.outline(ui.px({x-549,y-302,1098,608}),chrome::border,s);
        fit({x-514,y-281,306,52},34,t("Settings"),white);
        if(noticeTime>0 || muted) fit({x-120,y-281,628,52},16,t(noticeTime>0?notice:"Audio muted"),chrome::hint,1);
        else if(renderer) fit({x-120,y-281,628,52},15,renderer->gpuName(),dim,1,1);
        for(int j=0;j<2;j++) {
            float left=j?x+22:x-514;
            fit({left,y-224,450,32},17,t(j?"Audio":"Graphics"),ice,0,1);
            box({left,y-187,492,1},rgb(0x51575b));
        }
        const auto& p=profile.prefs;
        const std::string values[]={languageName(profile.language),std::string(t(p.fullscreen?"Fullscreen":"Windowed")),
            p.graphics?graphicsNames[p.graphics]:std::string(t("Automatic")),
#ifdef __APPLE__
            std::string(t(p.rayQuality==2?"Full resolution":p.rayQuality==1?"Balanced":"Off")),
            std::string(t(p.msaa?"On":"Off")),
#else
            std::string(t(p.rt?"On":"Off")),
#endif
            std::string(t(p.fps?"On":"Off")),std::to_string(p.panSpeed)+"%",std::to_string(p.mouseSpeed)+"%",
            std::to_string(p.master)+"%",std::to_string(p.effects)+"%",std::to_string(p.voices)+"%",
            std::to_string(p.interfaceLevel)+"%",std::to_string(p.ambience)+"%",std::to_string(p.music)+"%"};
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
        const float note=ui.box(OptionLeft+int(OptMusic)).y+52;
        box({x+22,note,492,52},chrome::well);
        fit({x+40,note+3,451,23},16,t("Restart to apply graphics changes"),chrome::hint);
#ifdef __APPLE__
        fit({x+40,note+26,451,22},14,std::string(t("Ray tracing"))+"    /    Metal",dim,0,.65f);
#else
        fit({x+40,note+26,451,22},14,std::string(t("Ray tracing"))+"    /    Vulkan, DX12",dim,0,.65f);
#endif
        box({x-514,y+197,1028,1},rgb(0x41474b));
        for(int a:{OptionsReset,OptionsBack}) {
            Rect r=ui.box(a);
            const bool done=a==OptionsBack;
            box(r,done?chrome::primary(hover==a):chrome::button(hover==a));
            fit({r.x+8,r.y,r.w-16,r.h},18,t(done?"Back":"Restore defaults"),done?panelColor:white,.5f);
        }
    }
}
} // namespace tc
