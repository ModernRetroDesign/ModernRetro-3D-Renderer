// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileWorkbench.hpp>
#include <ModernRetro3dRenderer/ProfileBootstrap.hpp>
#include <ModernRetro3dRenderer/ProfileTemplates.hpp>
#ifdef MRR_WORKBENCH_LIBRARY
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#endif
#include <iostream>
#include <nlohmann/json.hpp>
#include <set>
#include <csignal>
namespace {volatile std::sig_atomic_t stopped{};void interrupt(int){stopped=1;}}

int main(int argc,char** argv) {
    try {
        std::signal(SIGINT,interrupt);
        std::filesystem::path database,catalogFile,profiles="profiles",output;
        std::vector<std::filesystem::path> reportFiles;
        bool inventory=false;
        bool bootstrap=false;
        mrr::analysis::Context context;
        std::string id,title,mode="enhanced2d";
        std::filesystem::path candidateFile;
        std::filesystem::path templateFile;
        std::filesystem::path draftRoot;
        std::vector<std::string> selectedRules;
        std::set<std::string> capabilities,observations,replaceTargets;
        for(int n=1;n<argc;++n) {
            const std::string_view arg=argv[n];
            if(arg=="--inventory") {inventory=true;continue;}
            if(arg=="--bootstrap") {bootstrap=true;continue;}
            if(n+1>=argc)throw std::runtime_error("Missing argument value");
            const std::filesystem::path value=argv[++n];
            if(arg=="--database")database=value;
            else if(arg=="--catalog")catalogFile=value;
            else if(arg=="--profiles")profiles=value;
            else if(arg=="--output")output=value;
            else if(arg=="--report") {if(reportFiles.size()>=128)throw std::runtime_error("Report count exceeds limit");reportFiles.push_back(value);}
            else if(arg=="--system")context.console=value.string();
            else if(arg=="--backend")context.backend=value.string();
            else if(arg=="--hash")context.romHash=value.string();
            else if(arg=="--revision")context.revision=value.string();
            else if(arg=="--configuration")context.configuration=value.string();
            else if(arg=="--id")id=value.string();
            else if(arg=="--name")title=value.string();
            else if(arg=="--mode")mode=value.string();
            else if(arg=="--candidates")candidateFile=value;
            else if(arg=="--template")templateFile=value;
            else if(arg=="--draft-root")draftRoot=value;
            else if(arg=="--rule"){if(selectedRules.size()>=128)throw std::runtime_error("Template selection limit");selectedRules.push_back(value.string());}
            else if(arg=="--capability")capabilities.insert(value.string());
            else if(arg=="--observation")observations.insert(value.string());
            else if(arg=="--replace-target")replaceTargets.insert(value.string());
            else throw std::runtime_error("Unknown profile-workbench argument");
        }
        if(inventory==bootstrap)throw std::runtime_error("Choose exactly one workbench action");
        if(bootstrap) {
            if(output.empty()||context.console.empty()||context.backend.empty()||context.revision.empty()||context.configuration.empty())
                throw std::runtime_error("Bootstrap requires output, system, backend, hash, revision, configuration, ID and name");
            mrr::ProfileManager manager(profiles);std::vector<mrr::analysis::Candidate> candidates;
            if(!candidateFile.empty())candidates=mrr::analysis::parseCandidates(mrr::analysis::readLocalJson(candidateFile));
            auto draft=mrr::authoring::bootstrap(manager,context,id,title,mode,candidates);
            if(!templateFile.empty()) {
                if(selectedRules.empty())throw std::runtime_error("Template application requires explicitly selected --rule IDs");
                const auto recipe=mrr::authoring::parseTemplate(mrr::analysis::readLocalJson(templateFile));
                auto result=mrr::authoring::applyTemplate(draft,recipe,selectedRules,capabilities,observations,replaceTargets);
                for(const auto& skipped:result.skipped)std::cout<<"Skipped "<<skipped<<'\n';
                for(const auto& conflict:result.conflicts)std::cout<<"Conflict "<<conflict<<'\n';
                draft=std::move(result.draft);
            }
            output=std::filesystem::absolute(output);std::filesystem::create_directories(output.parent_path());
            mrr::authoring::saveDraft(output,draft);
            std::cout<<"Saved inactive draft "<<draft.bundle.gameId<<" with "<<draft.proposals.size()<<" separate mapping proposals; no automatic semantic assignments\n";
            return 0;
        }
        if(database.empty()&&catalogFile.empty())throw std::runtime_error("Inventory requires an explicit database or local catalog");
        mrr::compatibility::Database catalog;
        if(!database.empty())catalog=mrr::compatibility::Database::parse(mrr::analysis::readLocalJson(database));
        std::vector<mrr::compatibility::Game> games=catalog.games();
        std::set<std::string> identities;
        for(const auto& g:games)identities.insert(g.system+"/"+g.backend.id+"/"+g.sha256);
        if(!catalogFile.empty()) {
#ifdef MRR_WORKBENCH_LIBRARY
            const auto discovered=mrr::compatibility::LibraryCatalog::parse(mrr::analysis::readLocalJson(catalogFile,16*1024*1024,2000000));
            for(const auto& entry:discovered.entries) {
                if(entry.member||!entry.executable||!entry.duplicateOf.empty()||entry.sha256.empty()||entry.backend.empty())continue;
                if(!identities.insert(entry.system+"/"+entry.backend+"/"+entry.sha256).second)continue;
                if(games.size()>=16384)throw std::runtime_error("Local inventory limit exceeded (16384 identities)");
                mrr::compatibility::Game g;g.id="library-"+entry.sha256.substr(0,40);g.system=entry.system;g.title=entry.title;
                g.sha256=entry.sha256;g.backend.id=entry.backend;g.region=entry.region;g.revision=entry.revision;g.format=entry.format;
                g.license="User-supplied local content; not redistributed";
                g.rationale={"Identity from the existing local catalog; this inventory does not rehash, execute or verify the game"};
                games.push_back(std::move(g));
            }
#else
            throw std::runtime_error("Local library-catalog integration is unavailable in this core-only build; use a sanitized compatibility database");
#endif
        }
        std::vector<mrr::compatibility::Report> reports;
        for(const auto& file:reportFiles)reports.push_back(mrr::compatibility::Report::parse(mrr::analysis::readLocalJson(file)));
        mrr::ProfileManager manager(profiles);
        const auto drafts=mrr::authoring::discoverDrafts(draftRoot.empty()?profiles/"generated":draftRoot);
        if(games.size()>256) {
            if(output.empty())throw std::runtime_error("Large inventory requires output for bounded shards");
            output=std::filesystem::absolute(output);std::filesystem::create_directories(output.parent_path());
            nlohmann::json parts=nlohmann::json::array(),summary=nlohmann::json::object();
            std::size_t scanned{};
            for(std::size_t start=0;start<games.size()&&!stopped;start+=128) {
                const auto planned=unsigned(std::min<std::size_t>(128,games.size()-start));
                const auto rows=mrr::authoring::inventory(std::span(games).subspan(start,planned),manager,reports,4096,[]{return stopped!=0;},{},drafts);
                scanned+=rows.size();const auto encoded=mrr::authoring::serializeInventory(rows,planned);
                const auto file=output.stem().string()+".part-"+std::to_string(start/128)+".json";
                mrr::analysis::writeLocalJson(output.parent_path(),file,encoded);
                parts.push_back(file);
                const auto document=nlohmann::json::parse(encoded);
                for(const auto& [key,value]:document.at("summary").items())
                    summary[key]=summary.value(key,std::uint64_t{})+value.get<std::uint64_t>();
            }
            const auto index=nlohmann::json{{"format","mrr-profile-inventory-index"},{"version",1},{"complete",scanned==games.size()},{"plannedRecords",games.size()},
                {"summary",summary},{"parts",parts},{"note","Catalog identity and profile inspection only; no new execution or semantic verification."}};
            mrr::analysis::writeLocalJson(output.parent_path(),output.filename(),index.dump(2));
            std::cout<<"Inventoried "<<scanned<<" / "<<games.size()<<" records in "<<parts.size()<<" bounded shards\n";return stopped?3:0;
        }
        const auto rows=mrr::authoring::inventory(games,manager,reports,4096,[]{return stopped!=0;},{},drafts);
        const auto encoded=mrr::authoring::serializeInventory(rows,unsigned(games.size()));
        if(output.empty())std::cout<<encoded<<'\n';
        else {
            output=std::filesystem::absolute(output);std::filesystem::create_directories(output.parent_path());
            mrr::analysis::writeLocalJson(output.parent_path(),output.filename(),encoded);
            std::cout<<"Inventoried "<<rows.size()<<" catalog records; output "<<output<<'\n';
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<"Profile workbench: "<<e.what()<<"\nUsage: --inventory --database FILE [--catalog FILE] [--profiles ROOT] [--draft-root ROOT] [--report FILE] [--output FILE]\n"
        "Or: --bootstrap --profiles ROOT --system ID --backend ID --hash SHA256 --revision REV --configuration ID --id ID --name TITLE --output NEW_ROOT [--mode MODE] [--candidates FILE]\n"
        "Template: --template FILE --rule ID [--capability NAME] [--observation NAME] [--replace-target TARGET]\n";return 1;}
}
