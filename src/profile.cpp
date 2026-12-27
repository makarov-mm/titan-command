#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include "profile.hpp"
#include "hud.hpp"

namespace tc {
namespace fs=std::filesystem;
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
    language=Language::English;
    std::ifstream in(file,std::ios::binary);
    std::string line;
    if(!std::getline(in,line) || line!="TITAN-COMMAND 1") return;
    if(std::getline(in,line)) for(int i=0;i<int(Language::Count);++i)
        if(line==localeCodes[i]) language=Language(i);
    while(std::getline(in,line)) {
        if(line.size()>256) continue;
        std::istringstream input(line);
        Plan p;
        auto& d=p.design;
        if(!(input>>d.drive>>d.hull>>d.left>>d.right>>d.roof>>std::quoted(p.name))) continue;
        if(d.drive<0 || d.drive>3 || (d.hull|d.left|d.right|d.roof)&~1) continue;
        if(p.name.empty() || p.name.size()>96 || !Hud::supports(p.name) ||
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
    for(auto& p:plans) {
        const auto& d=p.design;
        out<<d.drive<<' '<<d.hull<<' '<<d.left<<' '<<d.right<<' '<<d.roof<<' '<<std::quoted(p.name)<<'\n';
    }
    out.close();
    if(out && MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return true;
    fs::remove(tmp,ec);
    return false;
}
} // namespace tc
