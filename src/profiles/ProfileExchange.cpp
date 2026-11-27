// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <chrono>
#include <fstream>
#include <regex>
#include <sstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace mrr::authoring {
using namespace analysis::detail;
namespace {
constexpr std::size_t fileLimit=4*1024*1024,totalLimit=16*1024*1024,containerLimit=16*1024*1024;
void identifier(std::string_view id) {
    demand(std::regex_match(std::string(id),std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,95}")),"Invalid exchange identifier");
}
std::string pathKey(std::string_view path) {
    demand(!path.empty()&&path.size()<=240&&path.find('\\')==path.npos&&path.find(':')==path.npos,"Invalid package path");
    const std::filesystem::path p(path);demand(!p.is_absolute()&&!p.has_root_path(),"Absolute package path");
    auto part=p.begin();demand(part!=p.end(),"Empty package path");const auto category=part->string();
    demand(category=="systems"||category=="games"||category=="visuals"||category=="assets","Unrecognized package category");
    unsigned count{};for(const auto& component:p) {
        const auto s=component.string();demand(!s.empty()&&s!="."&&s!=".."&&s.back()!='.'&&s.back()!=' ',"Unsafe package path component");
        demand(std::regex_match(s,std::regex("[A-Za-z0-9_.-]+")),"Unsafe package path character");
        auto stem=component.stem().string();std::ranges::transform(stem,stem.begin(),[](unsigned char c){return char(std::tolower(c));});
        demand(!std::regex_match(stem,std::regex("con|prn|aux|nul|com[0-9]|lpt[0-9]")),"Reserved filesystem name");++count;
    }
    demand(count>=2&&count<=8,"Package path depth limit");const auto ext=p.extension().string();
    demand(ext==".json"||(category=="assets"&&(ext==".rgba"||ext==".gltf"||ext==".glb"||ext==".bin")),"Package file type is not permitted");
    if(category!="assets")demand(count==2&&ext==".json","Profile files must be JSON in their category");
    auto key=p.generic_string();std::ranges::transform(key,key.begin(),[](unsigned char c){return char(std::tolower(c));});return key;
}
Json rights(const Attribution& a) {
    demand(!a.author.empty()&&a.author.size()<=256&&!a.license.empty()&&a.license.size()<=256&&
        !a.source.empty()&&a.source.size()<=1024&&a.attribution.size()<=4096,"Missing or oversized provenance");
    return {{"author",a.author},{"license",a.license},{"source",a.source},{"attribution",a.attribution},
        {"redistributionAllowed",a.redistributionAllowed},{"originalReplacement",a.originalReplacement}};
}
Attribution rights(const Json& j) {
    fields(j,{"author","license","source","attribution","redistributionAllowed","originalReplacement"});
    Attribution a{text(j,"author"),text(j,"license"),text(j,"source",1024),text(j,"attribution",4096),
        j.at("redistributionAllowed").get<bool>(),j.at("originalReplacement").get<bool>()};static_cast<void>(rights(a));return a;
}
Json quality(const QualityEvidence& q) {
    for(const auto& s:{q.lastVerification,q.backendVersion,q.backendCommit,q.backendBinaryDigest,q.gameRevision,q.visualRevision})demand(s.size()<=256,"Quality identity limit");
    for(const auto* values:{&q.modes,&q.scenes,&q.objects,&q.animations,&q.missingAssets,&q.scenarios}) {
        demand(values->size()<=128,"Quality list limit");for(const auto& value:*values)demand(!value.empty()&&value.size()<=1024,"Quality entry limit");
    }
    for(const auto& mode:q.modes)static_cast<void>(readiness({},mode));
    demand(q.backendBinaryDigest.empty()||std::regex_match(q.backendBinaryDigest,std::regex("[a-f0-9]{64}")),"Invalid quality native digest");
    return {{"lastVerification",q.lastVerification},{"backendVersion",q.backendVersion},{"backendCommit",q.backendCommit},{"backendBinaryDigest",q.backendBinaryDigest},
        {"gameRevision",q.gameRevision},{"visualRevision",q.visualRevision},{"modes",q.modes},{"scenes",q.scenes},{"objects",q.objects},
        {"animations",q.animations},{"missingAssets",q.missingAssets},{"scenarios",q.scenarios}};
}
QualityEvidence quality(const Json& j) {
    fields(j,{"lastVerification","backendVersion","backendCommit","backendBinaryDigest","gameRevision","visualRevision","modes","scenes","objects","animations","missingAssets","scenarios"});
    QualityEvidence q;q.lastVerification=text(j,"lastVerification");q.backendVersion=text(j,"backendVersion");q.backendCommit=text(j,"backendCommit");
    q.backendBinaryDigest=text(j,"backendBinaryDigest");q.gameRevision=text(j,"gameRevision");q.visualRevision=text(j,"visualRevision");
    for(const auto key:{"modes","scenes","objects","animations","missingAssets","scenarios"})demand(j.at(key).is_array()&&j.at(key).size()<=128,"Quality evidence list limit");
    q.modes=j.at("modes").get<std::vector<std::string>>();q.scenes=j.at("scenes").get<std::vector<std::string>>();q.objects=j.at("objects").get<std::vector<std::string>>();
    q.animations=j.at("animations").get<std::vector<std::string>>();q.missingAssets=j.at("missingAssets").get<std::vector<std::string>>();q.scenarios=j.at("scenarios").get<std::vector<std::string>>();
    static_cast<void>(quality(q));return q;
}
void validate(const ProfilePackage& p,bool portable=true) {
    identifier(p.id);identifier(p.visual);static_cast<void>(rights(p.provenance));
    static_cast<void>(quality(p.evidence));
    if(portable)demand(p.provenance.redistributionAllowed,"Package requires an explicit redistribution declaration");
    demand(p.files.size()>=3&&p.files.size()<=128,"Package file count limit");
    demand(p.quality=="draft"||p.quality=="experimental"||p.quality=="partially-verified"||p.quality=="verified-scenes"||
        p.quality=="verified-scenarios"||p.quality=="stable-tested-scenarios","Unknown community quality class");
    demand(p.limitations.size()<=8192&&p.testReferences.size()<=128,"Package metadata limit");
    for(const auto& ref:p.testReferences)demand(!ref.empty()&&ref.size()<=1024,"Invalid test reference");
    std::set<std::string> paths;std::size_t total{};unsigned games{},visuals{},systems{};
    for(const auto& [path,bytes]:p.files) {
        demand(paths.insert(pathKey(path)).second,"Case-insensitive duplicate package path");
        demand(bytes.size()<=fileLimit&&bytes.size()<=totalLimit-total,"Package byte budget exceeded");total+=bytes.size();
        if(path.starts_with("assets/")) {
            const auto a=p.assetRights.find(path);demand(a!=p.assetRights.end(),"Every bundled asset requires separate provenance");
            static_cast<void>(rights(a->second));if(portable)demand(a->second.originalReplacement&&a->second.redistributionAllowed,"Community assets require original-replacement and redistribution declarations");
        }
        if(std::filesystem::path(path).extension()==".json") {
            const auto document=parseJson(bytes,fileLimit);
            if(path.starts_with("games/")) {
                ++games;demand(document.at("type")=="game"&&document.at("id")==p.id,"Package game identity mismatch");
                const auto& hashes=document.at("romHashes");demand(hashes.is_array()&&!hashes.empty()&&hashes.size()<=64,"Package requires game hashes");
                for(const auto& hash:hashes)demand(std::regex_match(hash.get<std::string>(),std::regex("[a-f0-9]{64}")),"Invalid game hash");
            }
            if(path.starts_with("visuals/")){++visuals;demand(document.at("type")=="visual"&&document.at("id")==p.visual&&document.at("game")==p.id,"Package visual identity mismatch");}
            if(path.starts_with("systems/")){++systems;demand(document.at("type")=="system","Invalid packaged system declaration");}
        }
    }
    demand(games==1&&visuals==1&&systems==1,"A portable package contains one game, visual and system");
    for(const auto& [file,a]:p.assetRights){static_cast<void>(a);demand(file.starts_with("assets/")&&p.files.contains(file),"Orphan asset provenance");}
}
std::string hex(std::string_view bytes) {
    constexpr char digits[]="0123456789abcdef";std::string result;result.reserve(bytes.size()*2);
    for(unsigned char c:bytes){result.push_back(digits[c>>4]);result.push_back(digits[c&15]);}return result;
}
std::string unhex(std::string_view encoded) {
    demand(encoded.size()%2==0&&encoded.size()<=fileLimit*2,"Invalid encoded file size");
    const auto digit=[](char c)->unsigned {if(c>='0'&&c<='9')return unsigned(c-'0');if(c>='a'&&c<='f')return unsigned(c-'a'+10);throw std::runtime_error("Invalid file hex encoding");};
    std::string bytes;bytes.reserve(encoded.size()/2);for(std::size_t i=0;i<encoded.size();i+=2)bytes.push_back(char(digit(encoded[i])*16+digit(encoded[i+1])));return bytes;
}
void safeParent(const std::filesystem::path& path) {
    const auto absolute=std::filesystem::absolute(path);auto current=absolute.root_path();
    for(const auto& part:absolute.relative_path()) {
        current/=part;demand(!std::filesystem::is_symlink(current),"Linked exchange directory is not accepted");
#ifdef _WIN32
        const auto attributes=GetFileAttributesW(current.c_str());
        demand(attributes==INVALID_FILE_ATTRIBUTES||!(attributes&FILE_ATTRIBUTE_REPARSE_POINT),"Reparse points are not accepted in exchange paths");
#endif
    }
}
void publish(const std::filesystem::path& from,const std::filesystem::path& to) {
#ifdef _WIN32
    demand(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH)!=0,"Import destination exists or atomic publication failed");
#elif defined(__linux__) && defined(SYS_renameat2)
    demand(syscall(SYS_renameat2,AT_FDCWD,from.c_str(),AT_FDCWD,to.c_str(),1)==0,"Import destination exists or atomic publication failed");
#else
    throw std::runtime_error("Atomic directory publication without replacement is unavailable on this platform");
#endif
}
struct RemoveOwned {
    std::filesystem::path path;
    ~RemoveOwned(){if(!path.empty()){std::error_code ec;std::filesystem::remove_all(path,ec);}}
};
std::vector<std::string> changes(const ProfilePackage& a,const ProfilePackage& b) {
    std::set<std::string> keys;for(const auto& [key,unused]:a.files){static_cast<void>(unused);keys.insert(key);}
    for(const auto& [key,unused]:b.files){static_cast<void>(unused);keys.insert(key);}
    std::vector<std::string> out;for(const auto& key:keys) {
        if(!a.files.contains(key)){out.push_back("added "+key);continue;}if(!b.files.contains(key)){out.push_back("removed "+key);continue;}
        if(a.files.at(key)==b.files.at(key))continue;
        if(std::filesystem::path(key).extension()==".json") {
            const auto diff=Json::diff(parseJson(a.files.at(key),fileLimit),parseJson(b.files.at(key),fileLimit));
            for(const auto& op:diff)out.push_back(key+" "+op.at("op").get<std::string>()+" "+op.at("path").get<std::string>());
        }else out.push_back("changed "+key);
    }
    Json left=Json::object(),right=Json::object();for(const auto& [path,value]:a.assetRights)left[path]=rights(value);
    for(const auto& [path,value]:b.assetRights)right[path]=rights(value);
    if(a.quality!=b.quality||a.limitations!=b.limitations||rights(a.provenance)!=rights(b.provenance)||left!=right||a.testReferences!=b.testReferences||quality(a.evidence)!=quality(b.evidence))out.push_back("changed package metadata");
    demand(out.size()<=8192,"Revision difference budget exceeded");return out;
}
}
void publishNewRoot(const std::filesystem::path& staged,const std::filesystem::path& destination) {
    safeParent(staged);safeParent(destination.parent_path());
    const auto from=std::filesystem::canonical(staged),parent=std::filesystem::canonical(destination.parent_path());
    demand(from.parent_path()==parent&&std::filesystem::is_directory(from)&&destination.filename()!="."&&destination.filename()!=".."&&!destination.filename().empty(),"Invalid staged authoring root");
    publish(from,parent/destination.filename());
}
static ProfilePackage collect(ProfileManager& manager,std::string_view visual,Attribution provenance,const std::map<std::string,Attribution>& assetRights,bool portable) {
    const auto prepared=manager.prepare(visual);ProfilePackage p;p.id=prepared->game;p.visual=prepared->id;p.provenance=std::move(provenance);p.assetRights=assetRights;
    const auto root=std::filesystem::canonical(manager.root());safeParent(root);
    std::size_t total{};
    demand(prepared->dependencies.size()<=128,"Package dependency count limit");
    for(const auto& [path,unused]:prepared->dependencies) {
        static_cast<void>(unused);safeParent(path);demand(std::filesystem::is_regular_file(path)&&std::filesystem::hard_link_count(path)==1,"Unsafe or missing package dependency");
        const auto relative=path.lexically_relative(root).generic_string();static_cast<void>(pathKey(relative));const auto size=std::filesystem::file_size(path);
        demand(size<=fileLimit&&size<=totalLimit-total,"Dependency file/aggregate budget exceeded");total+=std::size_t(size);
        std::ifstream input(path,std::ios::binary);std::string bytes(std::size_t(size),'\0');
        demand(bool(input.read(bytes.data(),std::streamsize(size)))&&input.peek()==EOF,"Dependency changed during collection");p.files.emplace(relative,std::move(bytes));
    }
    validate(p,portable);return p;
}
ProfilePackage collectPackage(ProfileManager& manager,std::string_view visual,Attribution provenance,const std::map<std::string,Attribution>& assetRights){return collect(manager,visual,std::move(provenance),assetRights,true);}
ProfilePackage collectSnapshot(ProfileManager& manager,std::string_view visual,std::string author) {
    Attribution privateSource{std::move(author),"Unreviewed private source","Local workspace","No redistribution declaration",false,false};
    std::map<std::string,Attribution> assets;const auto prepared=manager.prepare(visual);const auto root=std::filesystem::canonical(manager.root());
    for(const auto& [file,unused]:prepared->dependencies){static_cast<void>(unused);const auto relative=file.lexically_relative(root).generic_string();if(relative.starts_with("assets/"))assets.emplace(relative,privateSource);}
    return collect(manager,visual,std::move(privateSource),assets,false);
}
void attachQualityClaim(ProfilePackage& p,const compatibility::Report& r) {
    validate(p);demand(r.outcome==compatibility::Outcome::passed&&r.executed&&r.executed==r.planned&&r.stages[3].status==compatibility::Status::verified&&
        r.gameProfile==p.id&&r.visualProfile==p.visual,"Quality claim requires a passing profile-specific scenario");
    std::optional<Json> game,visual;std::string visualBytes;
    for(const auto& [path,bytes]:p.files) {
        if(path.starts_with("games/")){game=parseJson(bytes,fileLimit);demand(revisionChecksum(bytes)==r.gameRevision,"Quality claim game revision differs");}
        if(path.starts_with("visuals/")){visual=parseJson(bytes,fileLimit);visualBytes=bytes;}
    }
    demand(game&&visual&&std::ranges::any_of(game->at("romHashes"),[&](const auto& hash){return hash.template get<std::string>()==r.sha256;}),"Quality claim content mismatch");
    demand(game->at("system")==r.system&&std::ranges::any_of(game->at("backends"),[&](const auto& backend){return backend.template get<std::string>()==r.backend.id;}),"Quality claim system/backend mismatch");
    std::string fingerprint=visualBytes;for(const auto& [path,bytes]:p.files){static_cast<void>(path);fingerprint+=revisionChecksum(bytes);}
    demand(revisionChecksum(fingerprint)==r.visualRevision,"Quality claim visual/dependency revision differs");
    QualityEvidence q;q.lastVerification=r.date;q.backendVersion=r.backend.version;q.backendCommit=r.backend.commit;q.backendBinaryDigest=r.backend.binaryDigest;
    q.gameRevision=r.gameRevision;q.visualRevision=r.visualRevision;q.modes={visual->at("rendering").at("mode").get<std::string>()};q.scenarios={r.scenario};
    const auto manifest=compatibility::Manifest::parse(r.manifest);std::set<std::string> scenes,objects,animations;
    for(const auto& ref:manifest.references)if(!ref.scene.empty())scenes.insert(ref.scene);
    for(const auto& checkpoint:r.checkpoints)for(const auto& object:checkpoint.objects) {
        if(object.source)objects.insert(std::to_string(*object.source));if(!object.clip.empty())animations.insert(object.clip);
    }
    q.scenes.assign(scenes.begin(),scenes.end());q.objects.assign(objects.begin(),objects.end());q.animations.assign(animations.begin(),animations.end());
    static_cast<void>(quality(q));p.evidence=std::move(q);if(std::ranges::find(p.testReferences,r.id)==p.testReferences.end())p.testReferences.push_back(r.id);
}
static std::string serializeContainer(const ProfilePackage& p,bool portable) {
    validate(p,portable);Json entries=Json::array(),assets=Json::object();for(const auto& [path,bytes]:p.files)entries.push_back({{"path",path},{"bytes",bytes.size()},{"encoding","hex"},{"data",hex(bytes)}});
    for(const auto& [path,a]:p.assetRights)assets[path]=rights(a);
    const auto encoded=Json{{"format",portable?"mrr-profile-package":"mrr-private-profile-snapshot"},{"version",1},{"id",p.id},{"visual",p.visual},{"qualityClaim",p.quality},
        {"localVerification",false},{"limitations",p.limitations},{"provenance",rights(p.provenance)},
        {"testReferences",p.testReferences},{"qualityEvidence",quality(p.evidence)},{"assetRights",assets},{"files",entries}}.dump();demand(encoded.size()<=containerLimit,"Package container budget exceeded");return encoded;
}
std::string serializePackage(const ProfilePackage& p){return serializeContainer(p,true);}
static ProfilePackage parseContainer(std::string_view encoded,bool portable) {
    const auto j=parseJson(encoded,containerLimit,2000000);fields(j,{"format","version","id","visual","qualityClaim","localVerification","limitations","provenance","testReferences","qualityEvidence","assetRights","files"});
    demand((j.at("format")=="mrr-profile-package"||(!portable&&j.at("format")=="mrr-private-profile-snapshot"))&&j.at("version")==1,"Unsupported profile package version");demand(j.at("localVerification")==false,"Imported quality cannot confer local verification");
    ProfilePackage p;p.id=text(j,"id",96);p.visual=text(j,"visual",96);p.quality=text(j,"qualityClaim",64);p.limitations=text(j,"limitations",8192);p.provenance=rights(j.at("provenance"));
    if(j.contains("qualityEvidence"))p.evidence=quality(j.at("qualityEvidence"));
    demand(j.at("testReferences").is_array()&&j.at("testReferences").size()<=128,"Test reference limit");p.testReferences=j.at("testReferences").get<std::vector<std::string>>();
    demand(j.at("assetRights").is_object()&&j.at("assetRights").size()<=125,"Asset rights limit");for(const auto& [path,a]:j.at("assetRights").items())p.assetRights.emplace(path,rights(a));
    demand(j.at("files").is_array()&&j.at("files").size()<=128,"Package file count limit");std::size_t total{};
    for(const auto& file:j.at("files")) {
        fields(file,{"path","bytes","encoding","data"});const auto path=text(file,"path",240);static_cast<void>(pathKey(path));
        const auto size=unsignedValue(file.at("bytes"));demand(size<=fileLimit&&size<=totalLimit-total,"Package byte budget exceeded");total+=size;demand(file.at("encoding")=="hex","Unsupported package encoding");
        auto bytes=unhex(text(file,"data",fileLimit*2));demand(bytes.size()==size,"Package file length mismatch");demand(p.files.emplace(path,std::move(bytes)).second,"Duplicate package file");
    }
    validate(p,portable);return p;
}
ProfilePackage parsePackage(std::string_view encoded){return parseContainer(encoded,true);}
static void stageProfileRoot(const std::filesystem::path& newRoot,const ProfilePackage& p,bool portable) {
    validate(p,portable);safeParent(newRoot.parent_path());const auto parent=std::filesystem::canonical(newRoot.parent_path());const auto destination=parent/newRoot.filename();
    demand(!destination.filename().empty()&&destination.filename()!="."&&destination.filename()!=".."&&!std::filesystem::exists(destination),"Import destination already exists or is invalid");
    const auto stage=parent/(".package-stage-"+p.id);demand(std::filesystem::create_directory(stage),"Package staging directory already exists");RemoveOwned cleanup{stage};
    for(const auto& [path,bytes]:p.files) {
        const auto file=stage/std::filesystem::path(path);std::filesystem::create_directories(file.parent_path());std::ofstream stream(file,std::ios::binary|std::ios::trunc);
        stream.write(bytes.data(),std::streamsize(bytes.size()));stream.close();demand(bool(stream),"Unable to stage package file");
    }
    ProfileManager manager(stage);std::ostringstream diagnostics;for(const auto& e:manager.discover()){demand(e.error.empty(),"Invalid imported profile: "+e.error);manager.validate(e.path,diagnostics);}
    const auto prepared=manager.prepare(p.visual);demand(prepared->game==p.id,"Imported identity mismatch");
    for(const auto& warning:prepared->warnings)demand(!warning.starts_with("Asset ")&&warning.find("module unavailable")==warning.npos,"Imported asset unavailable: "+warning);
    std::set<std::string> dependencies;for(const auto& [path,unused]:prepared->dependencies){static_cast<void>(unused);dependencies.insert(path.lexically_relative(stage).generic_string());}
    for(const auto& [path,unused]:p.files){static_cast<void>(unused);demand(dependencies.contains(path),"Unreferenced package payload");}
    auto manifest=parseJson(serializeContainer(p,portable),containerLimit,2000000);manifest.erase("files");manifest["format"]=portable?"mrr-community-import":"mrr-private-checkout";manifest["activationRequired"]=true;
    manifest["includedFiles"]=Json::array();for(const auto& [path,unused]:p.files){static_cast<void>(unused);manifest["includedFiles"].push_back(path);}
    analysis::writeLocalJson(stage,"community-import.json",manifest.dump(2));
    demand(!std::filesystem::exists(destination),"Import destination was claimed during validation");publishNewRoot(stage,destination);cleanup.path.clear();
}
void quarantinePackage(const std::filesystem::path& root,const ProfilePackage& p){stageProfileRoot(root,p,true);}
RevisionStore::RevisionStore(std::filesystem::path root):root_(std::filesystem::canonical(root)){safeParent(root);demand(std::filesystem::is_directory(root_),"Revision root is not a directory");}
std::string RevisionStore::head() const {
    if(!std::filesystem::exists(root_/"head.json"))return {};safeParent(root_/"head.json");return analysis::readLocalJson(root_/"head.json",4096);
}
Revision RevisionStore::read(std::string_view id) const {
    identifier(id);const auto path=root_/(std::string(id)+".json");safeParent(path);const auto j=parseJson(analysis::readLocalJson(path,totalLimit,2000000),containerLimit,2000000);
    fields(j,{"format","version","id","parent","author","timestamp","validation","testReferences","changed","snapshot"});demand(j.at("format")=="mrr-profile-revision"&&j.at("version")==1&&j.at("id")==std::string(id),"Invalid profile revision");
    Revision r;r.id=text(j,"id",96);r.parent=text(j,"parent",96);r.author=text(j,"author");r.timestamp=text(j,"timestamp",64);r.validation=text(j,"validation");
    demand(j.at("changed").size()<=8192&&j.at("testReferences").size()<=128,"Revision metadata budget exceeded");r.changed=j.at("changed").get<std::vector<std::string>>();r.testReferences=j.at("testReferences").get<std::vector<std::string>>();r.snapshot=parseContainer(j.at("snapshot").dump(),false);return r;
}
Revision RevisionStore::save(const ProfilePackage& p,std::string author,std::string expectedHead,std::vector<std::string> refs) {
    demand(!author.empty()&&author.size()<=256&&refs.size()<=128,"Revision author/test reference limit");const auto encoded=serializeContainer(p,false);
    const auto lock=root_/".revision-lock";demand(std::filesystem::create_directory(lock),"Another revision writer owns the store");RemoveOwned lockCleanup{lock};demand(head()==expectedHead,"Conflicting edits: persisted head differs from expected head");
    Revision r;r.snapshot=p;r.author=std::move(author);r.testReferences=std::move(refs);
    if(!expectedHead.empty()) {
        const auto h=parseJson(expectedHead,4096);fields(h,{"format","version","revision"});demand(h.at("format")=="mrr-profile-head"&&h.at("version")==1,"Unsupported revision head");r.parent=text(h,"revision",96);const auto previous=read(r.parent);
        demand(previous.snapshot.id==p.id,"Revision belongs to another profile; use a separate store for Save As");r.changed=changes(previous.snapshot,p);
    }else for(const auto& [key,unused]:p.files){static_cast<void>(unused);r.changed.push_back("added "+key);}
    const auto stamp=std::chrono::system_clock::now().time_since_epoch();r.timestamp=std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(stamp).count())+"ms-unix-utc";
    r.id="r-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());identifier(r.id);
    const auto validation=root_/(".validate-"+r.id);stageProfileRoot(validation,p,false);RemoveOwned validationCleanup{validation};const auto file=r.id+".json";demand(!std::filesystem::exists(root_/file),"Revision ID collision");
    const auto record=Json{{"format","mrr-profile-revision"},{"version",1},{"id",r.id},{"parent",r.parent},{"author",r.author},{"timestamp",r.timestamp},{"validation",r.validation},
        {"testReferences",r.testReferences},{"changed",r.changed},{"snapshot",parseJson(encoded,containerLimit,2000000)}};
    analysis::writeLocalJson(root_,file,record.dump(),2000000);analysis::writeLocalJson(root_,"head.json",Json{{"format","mrr-profile-head"},{"version",1},{"revision",r.id}}.dump());return r;
}
Revision RevisionStore::restore(std::string_view id,std::string author,std::string expectedHead){const auto previous=read(id);return save(previous.snapshot,std::move(author),std::move(expectedHead),previous.testReferences);}
std::vector<std::string> RevisionStore::compare(std::string_view a,std::string_view b) const{return changes(read(a).snapshot,read(b).snapshot);}
void RevisionStore::checkout(std::string_view id,const std::filesystem::path& newRoot) const{stageProfileRoot(newRoot,read(id).snapshot,false);}
} // namespace mrr::authoring
