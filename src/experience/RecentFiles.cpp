// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/RecentFiles.hpp>
#include "../project/ProjectIo.hpp"
#include "UiJson.hpp"
#include <algorithm>
#include <set>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace mrr::ui {
namespace {
using detail::need;
std::string utf8(const std::filesystem::path& path) {
    const auto text=path.u8string();return {text.begin(),text.end()};
}
}
void validateLocalReference(const std::filesystem::path& path) {
    const auto text=utf8(path);
    need(!text.empty()&&text.size()<=2048&&path.is_absolute(),"Absolute local file reference required");
    need(!text.starts_with("\\\\")&&!text.starts_with("//")&&text.find("://")==std::string::npos,
         "Remote/device references are not supported");
    need(std::ranges::none_of(text,[](unsigned char c){return c<32||c==127;}),"Invalid local reference text");
    static_cast<void>(nlohmann::json(text).dump());
}
void validateRecent(const RecentFile& entry) {
    need(entry.kind==FileKind::game||entry.kind==FileKind::project,"Unsupported recent entry kind");
    validateLocalReference(entry.path);
    if(!entry.firmware.empty())validateLocalReference(entry.firmware);
    need(entry.backend.size()<=32&&entry.system.size()<=64,"Recent metadata bound");
    for(const auto* text:{&entry.backend,&entry.system})
        need(std::ranges::all_of(*text,[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';}),"Invalid recent system/backend");
    if(entry.kind==FileKind::game)need(entry.sha256.size()==64&&std::ranges::all_of(entry.sha256,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}),"Exact recent game identity required");
    else need(entry.sha256.empty()&&entry.firmware.empty()&&entry.backend.empty()&&entry.system.empty(),"Unexpected project recent metadata");
}
void validateLocalSelection(const std::filesystem::path& path) {
    validateLocalReference(path);
#ifdef _WIN32
    need(GetDriveTypeW(path.root_path().c_str())!=DRIVE_REMOTE,"Choose a file on a local drive");
#endif
}
std::string serializeRecent(const std::vector<RecentFile>& entries) {
    need(entries.size()<=12,"Recent entry bound");
    auto values=nlohmann::json::array();std::set<std::pair<FileKind,std::filesystem::path>> seen;
    for(const auto& e:entries) {
        validateRecent(e);need(seen.emplace(e.kind,e.path).second,"Duplicate recent reference");
        values.push_back({{"kind",e.kind==FileKind::game?"game":"project"},{"path",utf8(e.path)},
            {"firmware",utf8(e.firmware)},{"backend",e.backend},{"system",e.system},{"sha256",e.sha256}});
    }
    auto bytes=nlohmann::json{{"format","mrr-recent-files"},{"version",1U},{"entries",values}}.dump();
    need(bytes.size()<=65536,"Recent document byte bound");return bytes;
}
std::vector<RecentFile> parseRecent(std::string_view bytes) {
    const auto j=detail::parse(bytes,65536);
    need(j.is_object()&&j.size()==3&&j.at("format")=="mrr-recent-files"&&j.at("version").is_number_unsigned()&&j.at("version")==1,
         "Unsupported recent-file document");
    need(j.at("entries").is_array()&&j.at("entries").size()<=12,"Recent entry bound");
    std::vector<RecentFile> result;
    for(const auto& value:j.at("entries")) {
        need(value.is_object()&&value.size()==6&&(value.at("kind")=="game"||value.at("kind")=="project"),"Unsupported recent entry");
        RecentFile e;e.kind=value.at("kind")=="game"?FileKind::game:FileKind::project;
        const auto path=value.at("path").get<std::string>(),firmware=value.at("firmware").get<std::string>();
        e.path=std::filesystem::path(std::u8string(path.begin(),path.end()));
        e.firmware=std::filesystem::path(std::u8string(firmware.begin(),firmware.end()));
        e.backend=value.at("backend").get<std::string>();e.system=value.at("system").get<std::string>();e.sha256=value.at("sha256").get<std::string>();
        result.push_back(std::move(e));
    }
    static_cast<void>(serializeRecent(result));return result;
}
RecentStore::RecentStore(std::filesystem::path root):root_(std::move(root)) {
    need(!root_.empty(),"Existing private interface root required");
    root_=std::filesystem::absolute(root_);project::safeRoot(root_);
}
std::vector<RecentFile> RecentStore::load()const {
    project::Lease lease(project::confined(root_,"recent-files.lock"));
    const auto path=project::confined(root_,"recent-files.json");
    return std::filesystem::exists(path)?parseRecent(project::readFile(path,65536)):std::vector<RecentFile>{};
}
void RecentStore::remember(const RecentFile& entry) {
    validateRecent(entry);
    project::Lease lease(project::confined(root_,"recent-files.lock"));
    const auto path=project::confined(root_,"recent-files.json");
    auto entries=std::filesystem::exists(path)?parseRecent(project::readFile(path,65536)):std::vector<RecentFile>{};
    std::erase_if(entries,[&](const auto& old){return old.kind==entry.kind&&old.path==entry.path;});
    entries.insert(entries.begin(),entry);if(entries.size()>12)entries.resize(12);
    project::atomicJson(root_,"recent-files.json",nlohmann::json::parse(serializeRecent(entries)));
}
}
