// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/StateStore.hpp>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace mrr::savestate {
namespace {
struct Handle {HANDLE value=INVALID_HANDLE_VALUE;~Handle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
void demand(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
void ensureDirectory(const std::filesystem::path& path){
    auto current=path.root_path();
    for(const auto& component:path.relative_path()){
        current/=component;std::error_code ignored;std::filesystem::create_directory(current,ignored);
        const auto attr=GetFileAttributesW(current.c_str());
        demand(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),"Private state directory unavailable or linked");
    }
}
bool fileExists(const std::filesystem::path &path){
    const auto attr=GetFileAttributesW(path.c_str());if(attr==INVALID_FILE_ATTRIBUTES){
        demand(GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND,"State file attributes unavailable");return false;
    }
    demand(!(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),"State payload is linked or not a regular file");return true;
}
std::vector<std::uint8_t> readFile(const std::filesystem::path& path){
    Handle file;file.value=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    demand(file.value!=INVALID_HANDLE_VALUE,"State slot is missing or unreadable");BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER size{};
    demand(GetFileInformationByHandle(file.value,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),"Linked/non-file state rejected");
    demand(GetFileSizeEx(file.value,&size)&&size.QuadPart>=96&&size.QuadPart<=static_cast<LONGLONG>(maxPayloadBytes+maxAdapterBytes+16*1024+96),"State file length outside limits");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size.QuadPart));DWORD count{};
    demand(ReadFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr)&&count==bytes.size(),"State file read failed");return bytes;
}
void writeNew(const std::filesystem::path& path,std::span<const std::uint8_t> bytes){
    Handle file;file.value=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    demand(file.value!=INVALID_HANDLE_VALUE,"Could not create private state staging file; previous slot retained");DWORD count{};
    demand(WriteFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr)&&count==bytes.size()&&FlushFileBuffers(file.value),"State staging write/flush failed; previous slot retained");
}
std::string suffix(){return std::to_string(GetCurrentProcessId())+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());}
std::string slotName(unsigned slot){demand(slot<=maxSlot,"Invalid state slot");return slot?"slot-"+std::to_string(slot):"quick";}
bool beneath(const std::filesystem::path& path,const std::filesystem::path& parent){
    const auto child=std::filesystem::path(path).make_preferred().native();
    auto prefix=std::filesystem::path(parent).make_preferred().native();
    if(child.size()==prefix.size()&&CompareStringOrdinal(child.data(),int(child.size()),prefix.data(),int(prefix.size()),TRUE)==CSTR_EQUAL)return true;
    if(prefix.back()!=L'\\')prefix+=L'\\';
    return child.size()>=prefix.size()&&CompareStringOrdinal(child.data(),int(prefix.size()),prefix.data(),int(prefix.size()),TRUE)==CSTR_EQUAL;
}
}
struct Store::State {
    std::filesystem::path root,folder;
    Identity identity;
    Handle lease;
    std::filesystem::path file(unsigned slot)const{return folder/(slotName(slot)+".mrrstate");}
    std::filesystem::path backup(unsigned slot)const{return folder/(slotName(slot)+".previous.mrrstate");}
};
Store::Store(std::filesystem::path root,Identity identity,std::filesystem::path forbidden):state_(std::make_unique<State>()){
    // Validate identity before incorporating its path components.
    demand(!identity.backend.empty()&&!identity.system.empty()&&identity.gameSha256.size()==64,"Invalid state storage identity");
    const auto safe=[](std::string_view value){return std::ranges::all_of(value,[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';});};
    demand(safe(identity.backend)&&safe(identity.system)&&std::ranges::all_of(identity.gameSha256,[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');}),"Unsafe state path identity");
    auto& s=*state_;s.identity=std::move(identity);s.root=std::filesystem::absolute(root).lexically_normal();
    demand(!root.empty()&&s.root!=s.root.root_path(),"A dedicated private state directory is required");
    if(!forbidden.empty())demand(!beneath(s.root,std::filesystem::absolute(forbidden).lexically_normal()),"Save-state directory must be outside the source repository");
    // A private external profile root must not bypass the source-tree boundary.
    // Also recognize worktrees, where .git is a file rather than a directory.
    for(auto parent=s.root;;parent=parent.parent_path()){
        demand(!std::filesystem::exists(parent/".git")&&
            !(std::filesystem::exists(parent/"AGENTS.md")&&std::filesystem::exists(parent/"CMakeLists.txt")),
            "Save-state directory must be outside source checkouts");
        if(parent==parent.parent_path())break;
    }
    s.folder=s.root/s.identity.backend/s.identity.system/s.identity.gameSha256;ensureDirectory(s.folder);
    for(const auto* name:{"save.ram","save.eeprom","save.flash",".mrr-save-lock"})
        demand(!fileExists(s.folder/name),"Native state directory overlaps cartridge battery-save storage; choose a separate root");
    const auto lock=s.folder/".mrr-state-lock";static_cast<void>(fileExists(lock));
    s.lease.value=CreateFileW(lock.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_HIDDEN|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    demand(s.lease.value!=INVALID_HANDLE_VALUE,"Save-state directory is in use or unavailable");
    const auto ignore=s.root/".gitignore";if(!fileExists(ignore)){const std::uint8_t content[]{'*','\n'};writeNew(ignore,content);}
}
Store::~Store()=default;
const std::filesystem::path& Store::directory()const{return state_->folder;}
Result<> Store::write(unsigned slot,const Packet& packet){
    if(packet.metadata.identity!=state_->identity)return Error{ErrorCode::incompatible,"State does not belong to this store"};
    auto encoded=encode(packet);if(auto* e=std::get_if<Error>(&encoded))return *e;
    try{
        auto& s=*state_;ensureDirectory(s.folder);const auto target=s.file(slot),backup=s.backup(slot);
        const bool exists=fileExists(target);static_cast<void>(fileExists(backup));
        const auto temporary=s.folder/(".mrr-state-stage-"+suffix());
        struct Cleanup{std::filesystem::path path;~Cleanup(){DeleteFileW(path.c_str());}}cleanup{temporary};
        writeNew(temporary,std::get<std::vector<std::uint8_t>>(encoded));
        if(exists){
            const auto previous=readFile(target);auto checked=decode(previous,s.identity);if(auto* e=std::get_if<Error>(&checked))return *e;
            const auto stagedBackup=s.folder/(".mrr-state-backup-"+suffix());Cleanup backupCleanup{stagedBackup};writeNew(stagedBackup,previous);
            demand(MoveFileExW(stagedBackup.c_str(),backup.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"Could not retain previous state backup; slot unchanged");
            demand(ReplaceFileW(target.c_str(),temporary.c_str(),nullptr,REPLACEFILE_IGNORE_MERGE_ERRORS,nullptr,nullptr),"Atomic state replacement failed; previous slot retained");
        }else demand(MoveFileExW(temporary.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH),"Atomic state publication failed; existing slot retained");
        return {};
    }catch(const std::exception& e){return Error{ErrorCode::io,e.what()};}
}
Result<Packet> Store::read(unsigned slot)const{
    try{return decode(readFile(state_->file(slot)),state_->identity);}catch(const std::exception& e){return Error{ErrorCode::io,e.what()};}
}
Result<std::vector<SlotInfo>> Store::list()const{
    try{
        std::vector<SlotInfo> result;
        for(unsigned slot=0;slot<=maxSlot;++slot){
            if(!fileExists(state_->file(slot)))continue;
            SlotInfo info;info.slot=slot;info.backup=fileExists(state_->backup(slot));auto packet=read(slot);
            if(auto* p=std::get_if<Packet>(&packet))info.metadata=std::move(p->metadata);else info.warning=std::get<Error>(packet).message;
            result.push_back(std::move(info));
        }return result;
    }catch(const std::exception& e){return Error{ErrorCode::io,e.what()};}
}
Result<> Store::remove(unsigned slot){
    try{
        for(const auto& path:{state_->file(slot),state_->backup(slot)})if(fileExists(path))demand(DeleteFileW(path.c_str()),"State slot/backup deletion failed");
        return {};
    }catch(const std::exception& e){return Error{ErrorCode::io,e.what()};}
}
} // namespace mrr::savestate
