#include "keys.hpp"
#include "layout_ui.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace tc;
namespace fs=std::filesystem;
void check(bool yes,const char* why) {
    if(!yes) throw std::runtime_error(why);
}
bool equal(Vec3 a,Vec3 b) { return std::abs(a.x-b.x)+std::abs(a.z-b.z)<.01f; }
int main(int argc,char** argv) {
    if(argc!=2 && argc!=3) return 2;
    const fs::path templates=argv[1];
    if(argc==3 && std::string_view(argv[2])=="--export") {
        for(int i=0;i<titan::arenaCount;++i) {
            if(!stockMap(Arena(i)).save(templates/mapFiles[i])) {
                std::cerr<<"Invalid stock sector "<<i<<'\n';
                return 1;
            }
        }
        return 0;
    }
    const auto folder=fs::temp_directory_path()/("tc-editor-"+std::to_string(processId()));
    check(fs::create_directory(folder),"test folder in use");
    for(int i=0;i<arenaCount;++i) {
        const auto m=SectorMap::read(templates/mapFiles[i]);
        check(m && m->arena==Arena(i) && m->valid(),"missing stock sector");
        const auto original=stockMap(m->arena);
        check(m->rich==original.rich && m->altered.none(),"changed stock grades or damage");
        for(int p=2;p<=8;++p) for(int j=0;j<p;++j)
            check(equal(m->starts[deploymentSeat(p,j)],startPoint(m->arena,p,j)),"start mismatch");
        for(int j=0;j<drillCount;++j) check(equal(m->drills[j],original.drills[j]),"rig mismatch");
        for(int layer:{0,1}) for(int j=0;j<24;++j)
            check(equal(m->ore[layer][j],original.ore[layer][j]),"ore mismatch");
        auto invalid=*m;
        invalid.starts[1]=invalid.starts[0];
        check(!invalid.valid(),"overlapping start");
        invalid=*m;
        invalid.drills[3].x=100000;
        check(!invalid.valid(),"out-of-bounds rig");
    }
    const auto bad=folder/"bad.tcmap";
    { std::ofstream out(bad);out<<"TCMAP 3 pier\nname No\n"; }
    check(!SectorMap::read(bad),"unknown version");
    check(stockMap(Arena::Pier).save(bad),"write");
    { std::ofstream out(bad,std::ios::app); out<<"drill 5 1"; }
    check(!SectorMap::read(bad),"junk after end");
    { std::ofstream out(bad);out<<std::string(17000,'x'); }
    check(!SectorMap::read(bad),"oversized input");

    auto owner=std::make_unique<Client>();
    auto& c=*owner;
    c.audio.mute(true);
    c.camera.width=1390;c.camera.height=820;
    auto& e=c.charts;
    e.templates=templates;
    e.user=folder;
    c.reset(Arena::Pier);
    c.togglePanel(Panel::Maps);
    auto click=[&](Vec2 p,int button=0) {
        c.pointer(p); c.press(button,false); c.release(button,false);
    };
    const auto r=LayoutUI(c).box(EditorOpen);
    click({r.x+10,r.y+10});
    check(c.panel==Panel::Editor && e.layer==0,"open editor");
    auto board=[&](Vec3 p) {click({51+30+330+p.x*.55f,36+56+330+p.z*.55f});};
    auto original=e.draft;
    board(original.starts[0]);
    board({580,0,500});
    check(e.message && e.selected==0 && e.history.empty(),"water blocked");
    board(original.starts[0]+Vec3{-10,0,0});
    check(!e.message && e.history.size()==1 && e.draft.starts[0].x==240,"move start");
    c.key('Z',true,false);
    check(e.history.empty() && equal(original.starts[0],e.draft.starts[0]),"undo");
    board(original.starts[0]);board({240,0,460});
    c.key('2',false,false);
    board(original.drills[0]);board({-450,0,20});
    check(e.draft.drills[0].x==-450,"move rig");
    c.key('3',false,false);
    board(original.ore[0][0]); board({160,0,490});
    check(e.draft.ore[0][0].z==490,"move seam");
    c.key('4',false,false);
    board(e.draft.ore[0][0]);
    check(e.draft.rich[0][0] && !e.draft.rich[1][0],"independent rich ore");
    const auto& lots=coverFor(Arena::Pier);
    int tenement=-1,bridge=-1;
    for(int i=0;i<citySiteCount;++i) {
        if(lots[i].kind==CoverKind::Tenement) tenement=i;
        if(lots[i].kind==CoverKind::WestApproach) bridge=i;
    }
    check(tenement>=0 && bridge>=0,"missing urban lots");
    c.key('5',false,false);
    board(lots[tenement].center); board(lots[bridge+1].center);
    check(e.draft.altered[tenement] && e.draft.altered[bridge],"ruin and open bridge");
    click({876,146});
    for(auto ch:std::wstring_view(L"Pier / 02")) c.character(ch);
    c.key(VK_RETURN,false,false);
    c.key('S',true,false);
    check(c.panel==Panel::Maps && e.library.size()==1 && e.choice.name=="Pier / 02","save and scan");
    const auto file=e.chosenFile;
    c.activate(EditorOpen);
    click({1150,210});
    check(e.layer==1,"switch to squad layer");
    c.key('4',false,false);board(e.draft.ore[1][0]);
    check(e.draft.rich[1][0],"edit squad layer");
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::Editor && e.discard,"discard prompt");
    c.key(VK_ESCAPE,false,false);
    check(c.panel==Panel::Maps && !e.choice.rich[1][0],"discard isolated changes");
    check(file.parent_path()==folder && fs::is_regular_file(file),"safe path");
    c.activate(Change+1);
    c.activate(MapLeft);
    check(e.chosenFile.empty() && e.choice.arena==Arena::Pier,"stock select");
    c.activate(MapLeft);
    check(e.chosenFile==file && e.choice.rich[0][0],"reload from library");
    c.activate(EditorOpen);
    e.draft.name="Dockland";
    c.key('S',true,false);
    check(e.library.size()==1 && e.choice.name=="Dockland","save changes");
    c.activate(StartMatch);
    check(c.panel==Panel::None && c.mapTitle()=="Dockland","launch custom");
    const auto& b=c.battle;
    check(b.bases[0].x==240 && b.relays[0].pos.x==-450,"custom simulation");
    check(!b.city[tenement].hp && b.city[bridge].open && b.city[bridge+1].open,"lot state");
    check(std::any_of(b.fields.begin(),b.fields.end(),[](auto& f){return !f.deposit && f.rich;}),"custom ore");
    c.togglePanel(Panel::Maps);
    c.activate(Change+1);c.activate(CancelMatch);c.restart(false);
    check(c.mapTitle()=="Dockland" && b.bases[0].x==240,"restart ignores abandoned selection");
    c.togglePanel(Panel::Maps);
    c.activate(Change);
    c.activate(StartMatch);
    check(c.charts.activeFile.empty() && b.bases[0].x==250 && b.city[tenement].hp>0,"stock restored");
    fs::remove(file); fs::remove(bad); fs::remove(folder);
    std::cout<<"Six sector templates and custom skirmish round trip passed.\n";
}
