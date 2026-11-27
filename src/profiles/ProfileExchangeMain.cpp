// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <iostream>

int main(int argc,char** argv) {
    using namespace mrr;using namespace analysis::detail;
    try {
        demand(argc==2,"Usage: mrr_profile_exchange REQUEST.json");
        const auto request=parseJson(analysis::readLocalJson(argv[1]));
        fields(request,{"action","profiles","visual","provenance","assetRights","output","package","destination","store","author","expectedHead","revision","otherRevision","report"});
        const auto action=text(request,"action",32);
        const auto attribution=[](const Json& j) {
            fields(j,{"author","license","source","attribution","redistributionAllowed","originalReplacement"});
            return authoring::Attribution{text(j,"author"),text(j,"license"),text(j,"source",1024),text(j,"attribution",4096),
                j.at("redistributionAllowed").get<bool>(),j.at("originalReplacement").get<bool>()};
        };
        if(action=="export") {
            ProfileManager manager(text(request,"profiles",1024));std::map<std::string,authoring::Attribution> rights;
            demand(request.at("assetRights").is_object()&&request.at("assetRights").size()<=125,"Asset rights limit");
            for(const auto& [path,value]:request.at("assetRights").items())rights.emplace(path,attribution(value));
            auto package=authoring::collectPackage(manager,text(request,"visual",96),attribution(request.at("provenance")),rights);
            if(request.contains("report")) {
                authoring::attachQualityClaim(package,compatibility::Report::parse(analysis::readLocalJson(text(request,"report",1024))));
                package.quality="verified-scenarios";
            }
            const auto output=std::filesystem::absolute(text(request,"output",1024));
            demand(!std::filesystem::exists(output),"Package destination exists; choose a new filename");
            analysis::writeLocalJson(output.parent_path(),output.filename(),authoring::serializePackage(package),2000000);
            std::cout<<"Exported data-only package for "<<package.id<<"; quality claims do not confer local verification\n";return 0;
        }
        if(action=="import") {
            const auto package=authoring::parsePackage(analysis::readLocalJson(text(request,"package",1024),16*1024*1024,2000000));
            authoring::quarantinePackage(std::filesystem::absolute(text(request,"destination",1024)),package);
            std::cout<<"Imported "<<package.id<<" into an isolated root; inspect quality, identity and assets before explicit activation\n";return 0;
        }
        authoring::RevisionStore revisions(text(request,"store",1024));
        if(action=="head"){std::cout<<(revisions.head().empty()?"null":revisions.head())<<'\n';return 0;}
        if(action=="compare") {
            std::cout<<Json(revisions.compare(text(request,"revision",96),text(request,"otherRevision",96))).dump(2)<<'\n';return 0;
        }
        if(action=="checkout"){revisions.checkout(text(request,"revision",96),std::filesystem::absolute(text(request,"destination",1024)));return 0;}
        if(action=="export-revision") {
            const auto output=std::filesystem::absolute(text(request,"output",1024));demand(!std::filesystem::exists(output),"Export destination already exists");
            analysis::writeLocalJson(output.parent_path(),output.filename(),authoring::serializePackage(revisions.read(text(request,"revision",96)).snapshot),2000000);return 0;
        }
        const auto expected=text(request,"expectedHead",4096);const auto author=text(request,"author");authoring::Revision result;
        if(action=="snapshot") {
            ProfileManager manager(text(request,"profiles",1024));result=revisions.save(authoring::collectSnapshot(manager,text(request,"visual",96),author),author,expected);
        }else if(action=="save-revision") {
            const auto package=authoring::parsePackage(analysis::readLocalJson(text(request,"package",1024),16*1024*1024,2000000));
            result=revisions.save(package,author,expected);
        }else if(action=="restore")result=revisions.restore(text(request,"revision",96),author,expected);
        else throw std::runtime_error("Unknown exchange action");
        std::cout<<Json{{"revision",result.id},{"parent",result.parent},{"changed",result.changed},{"head",revisions.head()},{"activated",false}}.dump(2)<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<"Profile exchange: "<<e.what()<<'\n';return 1;}
}
