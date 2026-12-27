#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include "profile.hpp"
#include "hud.hpp"

namespace tc {
namespace fs=std::filesystem;
constexpr size_t maxNameBytes=96;

std::string Profile::uniqueName(const std::string& base) const {
    // The byte limit applies to the whole UTF-8 name, including any suffix.
    std::string suffix;
    for(size_t number=plans.size()+1;;++number) {
        size_t end=std::min(base.size(),maxNameBytes-suffix.size());
        while(end && end<base.size() && (base[end]&0xc0)==0x80) --end;
        auto name=base.substr(0,end)+suffix;
        if(std::none_of(plans.begin(),plans.end(),[&](const Plan& p){return p.name==name;}))
            return name;
        suffix=" #"+std::to_string(number);
    }
}

fs::path Profile::defaultPath() {
    PWSTR local=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))) return {};
    fs::path result=fs::path(local)/"TitanCommand"/"blueprints.txt";
    CoTaskMemFree(local);
    return result;
}
void Profile::read(const fs::path& path) {
    file=path;
    plans.clear();
    prefs={};
    language=Language::English;
    std::ifstream in(file,std::ios::binary);
    std::string line;
    auto readLine=[&]() {
        if(!std::getline(in,line)) return false;
        if(!line.empty() && line.back()=='\r') line.pop_back();
        return true;
    };
    if(!readLine()) return;
    if(line.starts_with("\xef\xbb\xbf")) line.erase(0,3);
    if(line!="TITAN-COMMAND 1") return;
    if(readLine()) for(int i=0;i<int(Language::Count);++i)
        if(line==localeCodes[i]) language=Language(i);
    while(readLine()) {
        if(line.size()>256) continue;
        std::istringstream input(line);
        if(line.starts_with("options ")) {
            Preferences q;
            std::string tag;
            if(input>>tag>>q.master>>q.effects>>q.interfaceLevel>>q.ambience>>q.panSpeed>>q.fullscreen>>q.fps) {
                int music;
                if(input>>music) {
                    q.music=music;
                    int graphics;
                    if(input>>graphics) {
                        q.graphics=std::clamp(graphics,0,graphicsCount-1);
                        int speed,rt;
                        if(input>>speed) q.mouseSpeed=std::clamp(speed,50,300);
                        if(input>>rt) q.rt=rt!=0;
                    }
                    else q.fullscreen=true; // First launch with a legacy preferences record.
                }
                for(auto v:{&q.master,&q.effects,&q.interfaceLevel,&q.ambience,&q.music}) *v=std::clamp(*v,0,100);
                q.panSpeed=std::clamp(q.panSpeed,50,180);
                prefs=q;
            }
            continue;
        }
        Plan p;
        auto& d=p.design;
        if(!(input>>d.drive>>d.hull>>d.left>>d.right>>d.roof>>std::quoted(p.name))) continue;
        // Existing five-part combat plans have no suffix.
        std::string kind;
        if(input>>kind) {
            if(kind=="harvester") d.harvester=true;
            else if(kind=="ship") d.platform=1;
            else if(kind=="air") d.platform=2;
            else continue;
            if(input>>kind) continue;
        }
        if(!validDesign(d)) continue;
        if(p.name.empty() || p.name.size()>maxNameBytes || !Hud::supports(p.name) ||
           std::any_of(p.name.begin(),p.name.end(),[](unsigned char c){return c<32;})) continue;
        plans.push_back(std::move(p));
    }
}
bool Profile::write() const {
    if(file.empty()) return false;
    std::error_code ec;
    if(!file.parent_path().empty()) fs::create_directories(file.parent_path(),ec);
    if(ec) return false;
    auto tmp=file;
    tmp+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    if(!out) return false;
    out<<"TITAN-COMMAND 1\n"<<localeCodes[int(language)]<<'\n';
    out<<"options "<<prefs.master<<' '<<prefs.effects<<' '<<prefs.interfaceLevel<<' '<<prefs.ambience
       <<' '<<prefs.panSpeed<<' '<<int(prefs.fullscreen)<<' '<<int(prefs.fps)<<' '<<prefs.music<<' '<<prefs.graphics<<' '<<prefs.mouseSpeed<<' '<<int(prefs.rt)<<'\n';
    for(auto& p:plans) {
        const auto& d=p.design;
        out<<d.drive<<' '<<d.hull<<' '<<d.left<<' '<<d.right<<' '<<d.roof<<' '<<std::quoted(p.name)
           <<(d.platform==1?" ship":d.platform==2?" air":d.harvester?" harvester":"")<<'\n';
    }
    out.close();
    if(out && MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return true;
    fs::remove(tmp,ec);
    return false;
}
} // namespace tc
