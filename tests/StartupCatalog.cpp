// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <nlohmann/json.hpp>
#include <iostream>
int main(int argc,char **argv) {
    try {
        if(argc!=3)throw std::runtime_error("Expected profile root and a new private report path");
        auto &timeline=mrr::startup::timeline();timeline.reset("bounded catalog qualification, no GPU or emulator");
        std::unique_ptr<mrr::ProfileManager> manager;
        {mrr::startup::Scope phase("profile manager construction");manager=std::make_unique<mrr::ProfileManager>(argv[1]);}
        std::vector<mrr::ProfileEntry> entries;
        for(unsigned repeat=0;repeat<4;++repeat) {
            mrr::startup::Scope phase("catalog discovery and schema validation "+std::to_string(repeat));entries=manager->discover();
            for(const auto &e:entries)if(!e.error.empty())throw std::runtime_error("Catalog entry validation failed: "+e.id+" "+e.error);
        }
        std::vector<std::shared_ptr<const mrr::PreparedProfile>> held;
        std::size_t visual{},dependencies{},assets{};
        for(const auto &e:entries)if(e.type=="visual") {
            ++visual;
            if(held.size()>=3)continue;
            mrr::startup::Scope phase("profile and resource preparation "+std::to_string(held.size()));
            auto p=manager->prepare(e.id);dependencies+=p->dependencies.size();assets+=p->assets.size();held.push_back(std::move(p));
        }
        if(held.empty())throw std::runtime_error("Catalog fixture needs a real visual profile");
        timeline.note("catalog qualification",{{"entries",entries.size()},{"visuals",visual},{"prepared",held.size()},
            {"assets",assets},{"dependencies",dependencies},{"fileBound",192},{"jsonByteBound",8*1024*1024},
            {"nativeBackendCalls",0},{"firstPresentation","not part of this headless catalog measurement"},
            {"initialization","fresh ProfileManager per process; OS file cache uncontrolled"}});
        timeline.exportNew(std::filesystem::absolute(argv[2]));return 0;
    }catch(const std::exception &e){std::cerr<<"Catalog qualification: "<<e.what()<<'\n';return 1;}
}
