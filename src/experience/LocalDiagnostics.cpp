// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/LocalDiagnostics.hpp>
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include "../project/ProjectIo.hpp"
#include "UiJson.hpp"
#include <algorithm>
#include <array>
#include <set>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mrr::diagnostics {
using Json=nlohmann::json;
using ui::detail::need;
namespace {
constexpr std::array stages{"startup","interface-ready","project-review","recording","shutdown"};
constexpr std::array errors{"none","settings-unavailable","publication-failed","recording-failed","renderer-failed","journal-unavailable"};
constexpr std::array outcomes{"active","clean","unclean","unavailable","no-previous"};
constexpr std::array builds{"unverified","release","debug"};
bool digest(std::string_view value) {
    return value.size()==64&&std::ranges::all_of(value,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
// This rejects unknown categories, not attempts to redact arbitrary binary data.
void validatePayload(const Json& j) {
    need(j.is_object()&&j.size()==16&&j.at("format")=="mrr-diagnostic-summary"&&j.at("version")==1,"invalid diagnostic schema");
    need(j.at("application")=="ModernRetro3dRenderer"&&j.at("renderer")=="Vulkan","unknown application/renderer");
    need(digest(j.at("buildSha256").get<std::string>()),"invalid diagnostic build identity");
    project::semanticVersion(j.at("applicationVersion").get<std::string>());
    need(std::ranges::find(builds,j.at("configuration").get<std::string>())!=builds.end(),"invalid build configuration");
    need(j.at("dependencyPins")==Json{{"ares","0aafd85789215e84e1e43415c07d4c88461b7899"},{"sameboy","ea667ad79aa28409f034b1fd6da7304e1844750d"}},"unknown dependency identity");
    need(j.at("platform")=="windows"||j.at("platform")=="posix","invalid platform");
    for(const auto* key:{"gpuVendor","gpuDevice","vulkanApi"})
        need(j.at(key).is_number_unsigned()&&j.at(key).get<std::uint64_t>()<=UINT32_MAX,"invalid numeric device identity");
    need(j.at("validation").is_boolean()&&j.at("hdrEnabled").is_boolean(),"invalid diagnostic flags");
    need(std::ranges::find(stages,j.at("stage").get<std::string>())!=stages.end(),"invalid diagnostic stage");
    need(std::ranges::find(errors,j.at("error").get<std::string>())!=errors.end(),"invalid diagnostic error");
}
void publish(const std::filesystem::path& destination,std::string_view bytes) {
    need(bytes.size()<=16384,"diagnostic export bound");
    project::safeRoot(destination.parent_path());
    const auto name=destination.filename().generic_string();project::safeRelative(name);
    const auto final=project::confined(destination.parent_path(),name);
    need(!std::filesystem::exists(final),"diagnostic destination exists");
    const auto relative=".mrr-diagnostic-"+project::token();
    const auto stagingRoot=project::confined(destination.parent_path(),relative);
    need(std::filesystem::create_directory(stagingRoot),"exclusive diagnostic staging directory");
    const auto stage=project::confined(stagingRoot,"report.tmp");
    const auto cleanup=[&] {
        // Only the file inside our exclusively-created staging directory is
        // eligible for cleanup; never a competing destination or other data.
        if(std::filesystem::exists(stage))project::removeOwnedFile(stagingRoot,"report.tmp");
        need(std::filesystem::remove(stagingRoot),"diagnostic staging cleanup failed");
    };
    try {
        // NewFile closes before the publisher; output is never copied into its visible final name.
        project::writeNew(stage,bytes);
        need(project::sha256(project::readFile(stage,16384))==project::sha256(bytes),"diagnostic staging integrity");
        project::publishNewFile(stage,final);
    }catch(const files::PublicationError& e) {
        // A post-publication cleanup error must remain a publication error;
        // never retry or replace the final report.
        static_cast<void>(e);cleanup();
        throw;
    }catch(...) {
        cleanup();
        throw;
    }
    cleanup();
}
}
Preview preview(const Summary& s,Outcome prior) {
    need(unsigned(s.stage)<stages.size()&&unsigned(s.error)<errors.size()&&unsigned(prior)<outcomes.size()&&unsigned(s.configuration)<builds.size(),"unknown diagnostic enum");
    Json payload={{"format","mrr-diagnostic-summary"},{"version",1},{"application","ModernRetro3dRenderer"},
        {"buildSha256",s.buildSha256},{"renderer","Vulkan"},
        {"applicationVersion",s.applicationVersion},{"configuration",builds[unsigned(s.configuration)]},
        {"dependencyPins",{{"ares","0aafd85789215e84e1e43415c07d4c88461b7899"},{"sameboy","ea667ad79aa28409f034b1fd6da7304e1844750d"}}},
#ifdef _WIN32
        {"platform","windows"},
#else
        {"platform","posix"},
#endif
        {"gpuVendor",s.gpuVendor},{"gpuDevice",s.gpuDevice},{"vulkanApi",s.vulkanApi},
        {"validation",s.validation},{"hdrEnabled",s.hdrEnabled},{"stage",stages[unsigned(s.stage)]},{"error",errors[unsigned(s.error)]}};
    validatePayload(payload);
    Json report={{"format","mrr-local-diagnostic-bundle"},{"version",1},{"summary",payload},
        {"priorSession",outcomes[unsigned(prior)]},{"summarySha256",project::sha256(payload.dump())},
        {"exclusions","No paths, identifiers, logs, media, firmware, memory, saves, cards, captures, or recordings collected."}};
    auto bytes=report.dump(2)+"\n";Preview result{bytes,project::sha256(bytes)};validatePreview(result);return result;
}
void validatePreview(const Preview& p) {
    need(digest(p.sha256)&&project::sha256(p.document)==p.sha256,"reviewed diagnostic identity changed");
    const auto j=ui::detail::parse(p.document,16384);
    need(j.is_object()&&j.size()==6&&j.at("format")=="mrr-local-diagnostic-bundle"&&j.at("version")==1,"invalid diagnostic bundle");
    validatePayload(j.at("summary"));
    need(std::ranges::find(outcomes,j.at("priorSession").get<std::string>())!=outcomes.end(),"invalid session outcome");
    need(j.at("summarySha256")==project::sha256(j.at("summary").dump()),"diagnostic payload integrity");
    need(j.at("exclusions")=="No paths, identifiers, logs, media, firmware, memory, saves, cards, captures, or recordings collected.","unknown diagnostic categories");
}
void exportReviewed(const Preview& p,std::string_view consent,const std::filesystem::path& destination) {
    validatePreview(p);need(consent==p.sha256,"explicit consent to exact preview required");
    const auto target=std::filesystem::absolute(destination);
#ifdef _WIN32
    // Refuse UNC/device namespaces before any parent/source filesystem access.
    // The supported export path is an ordinary local fixed/removable/RAM drive.
    const auto drive=target.root_name().native();
    need(drive.size()==2&&drive[1]==L':'&&((drive[0]>=L'A'&&drive[0]<=L'Z')||(drive[0]>=L'a'&&drive[0]<=L'z')),
        "diagnostic export requires an ordinary local drive path");
    const auto type=GetDriveTypeW(target.root_path().c_str());
    need(type==DRIVE_FIXED||type==DRIVE_REMOVABLE||type==DRIVE_RAMDISK,"diagnostic export destination is not a supported local drive");
#endif
    publish(target,p.document);
}
struct Session::State {
    std::filesystem::path root;
    std::unique_ptr<project::Lease> lease;
    Outcome previous=Outcome::noPrevious;
    unsigned sequence{};
    bool available{},finished{};
};
Session::Session(std::filesystem::path root):state_(std::make_unique<State>()) {
    root=std::filesystem::absolute(root);project::safeRoot(root.parent_path());
    if(!std::filesystem::exists(root))need(std::filesystem::create_directory(root),"cannot create diagnostic directory");
    project::safeRoot(root);auto& s=*state_;s.root=std::filesystem::canonical(root);
    s.lease=std::make_unique<project::Lease>(project::confined(s.root,"session.lock"));
    std::set<unsigned> starts,ends;unsigned files=0;std::uintmax_t bytes=0;
    for(const auto& e:std::filesystem::directory_iterator(s.root)) {
        need(++files<=65,"diagnostic journal entry bound");
        const auto file=project::confined(s.root,e.path().filename().generic_string());
        need(std::filesystem::is_regular_file(file),"unknown diagnostic journal entry");
        const auto size=std::filesystem::file_size(file);bytes+=size;need(size<=1024&&bytes<=65536,"diagnostic journal size bound");
        if(e.path().filename()=="session.lock"){need(size==0,"unexpected diagnostic lease contents");continue;}
        const auto j=ui::detail::parse(project::readFile(file,1024),1024);
        need(j.is_object()&&j.size()==4&&j.at("format")=="mrr-session-marker"&&j.at("version")==1,"invalid session marker");
        need(j.at("sequence").is_number_unsigned(),"unsigned session sequence required");
        const auto number=j.at("sequence").get<std::uint64_t>();need(number>=1&&number<=32,"session count bound");
        const auto seq=unsigned(number);
        const auto kind=j.at("kind").get<std::string>();need(kind=="start"||kind=="clean","unknown session marker");
        need(e.path().filename()==("session-"+std::to_string(seq)+"-"+kind+".json"),"session marker filename mismatch");
        need((kind=="start"?starts:ends).insert(seq).second,"duplicate session marker");
    }
    for(const auto end:ends)need(starts.contains(end),"orphan clean session marker");
    for(unsigned seq=1;seq<=starts.size();++seq)need(starts.contains(seq),"noncontiguous session history");
    if(!starts.empty())s.previous=ends.contains(*starts.rbegin())?Outcome::clean:Outcome::unclean;
    if(starts.size()==32)return; // Preserve all previous evidence and stop collection.
    s.sequence=unsigned(starts.size()+1);
    publish(s.root/("session-"+std::to_string(s.sequence)+"-start.json"),
        Json{{"format","mrr-session-marker"},{"version",1},{"sequence",s.sequence},{"kind","start"}}.dump());
    s.available=true;
}
Session::~Session()=default;
Outcome Session::previous()const noexcept{return state_->previous;}
bool Session::capacityAvailable()const noexcept{return state_->available;}
void Session::finish() {
    auto& s=*state_;if(!s.available||s.finished)return;
    publish(s.root/("session-"+std::to_string(s.sequence)+"-clean.json"),
        Json{{"format","mrr-session-marker"},{"version",1},{"sequence",s.sequence},{"kind","clean"}}.dump());
    s.finished=true;
}
}
