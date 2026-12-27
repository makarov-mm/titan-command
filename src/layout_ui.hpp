#pragma once
#include "client.hpp"

namespace tc {
inline constexpr const char* maps[]={"Pier 07","Red Canyon","Polar Station","Jungle Ruins","Wind Cape","Sahara"};
inline constexpr const char* drives[]={"Wheels","Tracks","Legs","Hover"};
inline constexpr const char* parts[]={"Drive","Hull","Left weapon","Right weapon","Roof weapon"};
inline constexpr const char* variants[][2]={{"",""},{"Light","Heavy"},{"Rotary gun","Laser"},{"Rockets","Howitzer"}};
inline constexpr int plansPerPage=5;
enum Action { None, Block, Mini, ChooseMap, Help, Pause, Begin, AttackMove, Stop, All, Center,
              Resume, Restart, Exit, Auto, Languages, Workshop, Queue, PrevPage, NextPage,
              Name, Save, CopyPlan, DeletePlan, Back, Home,
              Change=30, DrillGo=40, Category=50, Card=60, Edit=80, Part=90, LanguageChoice=110 };
struct LayoutUI {
    float w,h,s,side,mid,deck,ws;
    explicit LayoutUI(const Client& c):w(c.camera.width/c.scale()),h(c.camera.height/c.scale()),s(c.scale()),
        side(w-330),mid(side/2),deck((h-510)/5),ws(w-493){}
    Rect px(Rect r) const { return {r.x*s,r.y*s,r.w*s,r.h*s}; }
    Rect box(int a) const {
        switch(a) {
            case Home:return {side+13,11,166,35};
            case Mini:return {side+14,52,302,179};
            case ChooseMap:return {16,16,269,58};
            case Languages:return {side-171,16,52,44};
            case Help:return {side-113,16,45,44};
            case Pause:return {side-62,16,45,44};
            case Begin:return {mid-174,h-158,348,39};
            case AttackMove: case Stop: case All: case Center:
                return {mid-113+129.f*(a-AttackMove),h-83,123,54};
            case Resume: return {w/2-214,h/2+142,205,44};
            case Restart:return {w/2+9,h/2+142,205,44};
            case Exit:return {w/2+9,h/2+83,205,44};
            case Auto:return {w/2-214,h/2+83,205,44};
            case Queue:return {side+14,h-134,302,54};
            case Workshop:return {side+14,h-65,302,50};
            case PrevPage:return {side+14,354,39,34};
            case NextPage:return {w-53,354,39,34};
            case Name:return {ws+32,116,427,49};
            case Save:return {ws+32,h-91,264,57};
            case CopyPlan:return {ws+308,h-91,151,57};
            case DeletePlan:return {ws+32,h-150,427,40};
            case Back:return {27,24,226,48};
        }
        if(a>=Category && a<Category+4) return {side+12+(a-Category)*77.f,304,75,43};
        if(a>=Card && a<Card+10)
            return {side+14+(a-Card)%2*154.f,358+(a-Card)/2*deck,148,deck-5};
        if(a>=Edit && a<Edit+plansPerPage) return {w-79,398+(a-Edit)*(deck-7),63,deck-12};
        if(a>=Change && a<Change+arenaCount)
            return {w/2-500+338.f*((a-Change)%3),h/2-187+205.f*((a-Change)/3),324,190};
        if(a>=DrillGo && a<DrillGo+3) return {mid-76+53.f*(a-DrillGo),16,46,46};
        if(a>=Part && a<Part+12) {
            int k=a-Part;
            int row=k<4?0:k/2-1;
            float cell=k<4?108.f:216.f;
            return {ws+32+(k<4?k:k%2)*cell,206+row*87.f,cell-6,43};
        }
        if(a>=LanguageChoice && a<LanguageChoice+int(Language::Count))
            return {w/2-169,h/2-172+55.f*(a-LanguageChoice),338,48};
        return {};
    }
    Rect planBox(int i) const {return {side+14,398+i*(deck-7),230,deck-12};}
};
} // namespace tc
