// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/StateStore.hpp>
#include <ModernRetro3dRenderer/StatePublication.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <set>
#include <cstring>
#include <cctype>

namespace mrr::savestate {
namespace {
using Json=nlohmann::json;
constexpr std::size_t fixedBytes=96,maxJson=16*1024;
void demand(bool okay,const char *message){if(!okay)throw std::runtime_error(message);}
bool sha(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
void text(std::string_view s,std::size_t max){demand(s.size()<=max&&s.find('\0')==s.npos,"State metadata text exceeds limits or contains NUL");}
void identity(const Identity &i){
    for(const auto *s:{&i.backend,&i.system}){text(*s,64);demand(!s->empty()&&std::ranges::all_of(*s,[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';}),"Invalid backend/system identifier");}
    for(const auto *s:{&i.version,&i.revision,&i.compatibility}){text(*s,256);demand(!s->empty(),"Missing state compatibility identity");}
    text(i.configuration,4096);demand(sha(i.gameSha256)&&sha(i.coreBinarySha256),"Invalid game/core SHA-256 identity");
}
Json jsonIdentity(const Identity &i){return {{"backend",i.backend},{"version",i.version},{"revision",i.revision},{"system",i.system},{"gameSha256",i.gameSha256},{"compatibility",i.compatibility},{"configuration",i.configuration},{"coreBinarySha256",i.coreBinarySha256}};}
void keys(const Json &j,std::initializer_list<std::string_view> names){demand(j.is_object()&&j.size()==names.size(),"Unknown/missing state metadata fields");for(auto n:names)demand(j.contains(n),"Missing state metadata field");}
Identity readIdentity(const Json &j){
    keys(j,{"backend","version","revision","system","gameSha256","compatibility","configuration","coreBinarySha256"});
    Identity i{j.at("backend").get<std::string>(),j.at("version").get<std::string>(),j.at("revision").get<std::string>(),j.at("system").get<std::string>(),j.at("gameSha256").get<std::string>(),j.at("compatibility").get<std::string>(),j.at("configuration").get<std::string>(),j.at("coreBinarySha256").get<std::string>()};identity(i);return i;
}
void metadata(const Metadata &m){
    identity(m.identity);demand(m.timestampUnixMs>0,"Invalid state timestamp");
    text(m.gameRevision,128);text(m.slotName,64);text(m.description,512);text(m.presentationProfile,256);
    demand(m.presentationProfile.empty()||std::ranges::all_of(m.presentationProfile,[](unsigned char c){return std::isalnum(c)||c=='-'||c=='_'||c=='.';}),"Presentation reference must be an ID, never a filesystem path");
}
void number(std::vector<std::uint8_t> &b,std::size_t at,std::uint64_t n,unsigned width){for(unsigned i=0;i<width;++i)b[at+i]=std::uint8_t(n>>(8*i));}
std::uint64_t number(std::span<const std::uint8_t>b,std::size_t at,unsigned width){std::uint64_t n{};for(unsigned i=0;i<width;++i)n|=std::uint64_t(b[at+i])<<(8*i);return n;}
std::size_t imageBytes(const Packet &p){return p.image.payload.size()+p.image.adapter.size();}
}
Result<std::vector<std::uint8_t>> encode(const Packet &p){
    try{
        metadata(p.metadata);demand(p.image.frame==p.metadata.frame&&intact(p.image),"State payload/frame integrity mismatch");
        const Json j={{"type","mrr-native-state"},{"version",1},{"identity",jsonIdentity(p.metadata.identity)},{"timestampUnixMs",p.metadata.timestampUnixMs},{"frame",p.metadata.frame},{"gameRevision",p.metadata.gameRevision},{"slotName",p.metadata.slotName},{"description",p.metadata.description},{"presentationProfile",p.metadata.presentationProfile},{"payloadSha256",p.image.payloadSha256},{"adapterSha256",p.image.adapterSha256}};
        const auto json=j.dump();demand(json.size()<=maxJson,"State metadata exceeds limit");
        const auto hash=cartridgeSha256(std::span(reinterpret_cast<const std::uint8_t*>(json.data()),json.size()));demand(hash.has_value(),"Metadata SHA-256 unavailable");
        std::vector<std::uint8_t> bytes(fixedBytes+json.size()+imageBytes(p));std::memcpy(bytes.data(),"MRRSTATE",8);
        number(bytes,8,1,4);number(bytes,12,json.size(),4);number(bytes,16,p.image.payload.size(),8);number(bytes,24,p.image.adapter.size(),8);std::memcpy(bytes.data()+32,hash->data(),64);
        auto out=bytes.begin()+fixedBytes;out=std::copy(json.begin(),json.end(),out);out=std::copy(p.image.payload.begin(),p.image.payload.end(),out);std::copy(p.image.adapter.begin(),p.image.adapter.end(),out);return bytes;
    }catch(const std::exception &e){return Error{ErrorCode::invalid,e.what()};}
}
Result<Packet> decode(std::span<const std::uint8_t> bytes,const Identity &expected){
    try{
        identity(expected);demand(bytes.size()>=fixedBytes&&std::memcmp(bytes.data(),"MRRSTATE",8)==0,"Not a ModernRetro3dRenderer native state");
        demand(number(bytes,8,4)==1,"Unsupported state container version");const auto jsize=number(bytes,12,4),native=number(bytes,16,8),adapter=number(bytes,24,8);
        demand(jsize&&jsize<=maxJson&&native&&native<=maxPayloadBytes&&adapter<=maxAdapterBytes,"State lengths exceed limits");
        demand(bytes.size()==fixedBytes+jsize+native+adapter,"Truncated state or trailing bytes");
        const auto js=bytes.subspan(fixedBytes,std::size_t(jsize));const auto hash=cartridgeSha256(js);
        demand(hash&&std::equal(hash->begin(),hash->end(),bytes.begin()+32),"State metadata checksum mismatch");
        std::vector<std::set<std::string>> objects;
        const auto j=Json::parse(js.begin(),js.end(),[&](int depth,Json::parse_event_t event,Json &value){
            demand(depth<12,"State metadata nesting exceeds limit");
            if(event==Json::parse_event_t::object_start)objects.emplace_back();
            if(event==Json::parse_event_t::key)demand(!objects.empty()&&objects.back().insert(value.get<std::string>()).second,"Duplicate state metadata key");
            if(event==Json::parse_event_t::object_end)objects.pop_back();return true;
        });
        keys(j,{"type","version","identity","timestampUnixMs","frame","gameRevision","slotName","description","presentationProfile","payloadSha256","adapterSha256"});
        demand(j.at("type")=="mrr-native-state"&&j.at("version").is_number_unsigned()&&j.at("version")==1,"Unsupported state metadata type/version");
        auto actual=readIdentity(j.at("identity"));if(actual!=expected)return Error{ErrorCode::incompatible,"State game/system/backend/revision/build/configuration does not match the loaded game"};
        demand(j.at("frame").is_number_unsigned()&&j.at("timestampUnixMs").is_number_integer(),"Invalid state frame/timestamp types");
        Packet p;p.metadata={std::move(actual),j.at("timestampUnixMs").get<std::int64_t>(),j.at("frame").get<std::uint64_t>(),j.at("gameRevision").get<std::string>(),j.at("slotName").get<std::string>(),j.at("description").get<std::string>(),j.at("presentationProfile").get<std::string>()};metadata(p.metadata);
        const auto payload=bytes.subspan(fixedBytes+std::size_t(jsize),std::size_t(native)),cache=bytes.last(std::size_t(adapter));
        p.image={{payload.begin(),payload.end()},{cache.begin(),cache.end()},p.metadata.frame,j.at("payloadSha256").get<std::string>(),j.at("adapterSha256").get<std::string>()};
        demand(intact(p.image),"State payload/publication checksum mismatch");static_cast<void>(publication(p.image.adapter));return p;
    }catch(const std::exception &e){return Error{ErrorCode::invalid,e.what()};}
}
LoadOutcome Transaction::load(const Image &image){
    if(owner_!=std::this_thread::get_id())return {false,false,blocked_,generation_,Error{ErrorCode::wrongThread,"Load must run at the owner frame boundary"}};
    auto* native=dynamic_cast<IEmulatorSaveState*>(&backend_);
    if(blocked_)return {false,false,true,generation_,Error{ErrorCode::recoveryFailure,"Timeline blocked after failed recovery; reset/reload before continuing",true}};
    if(!native||!native->stateCapabilities().save||!native->stateCapabilities().load)return {false,false,false,generation_,Error{ErrorCode::unsupported,"Native save/load is not qualified for this system"}};
    if(!intact(image))return {false,false,false,generation_,Error{ErrorCode::invalid,"State checksum/length mismatch"}};
    const auto capture=[&]()->Result<Image>{try{return native->saveState();}catch(const std::exception& e){return Error{ErrorCode::nativeFailure,e.what(),true};}catch(...){return Error{ErrorCode::nativeFailure,"Native save threw an unknown exception",true};}};
    const auto restore=[&](const Image& state)->Result<>{try{return native->loadState(state);}catch(const std::exception& e){return Error{ErrorCode::nativeFailure,e.what(),true};}catch(...){return Error{ErrorCode::nativeFailure,"Native load threw an unknown exception",true};}};
    auto recovery=capture();
    if(auto* e=std::get_if<Error>(&recovery)){if(e->stateMayHaveChanged){blocked_=true;++generation_;}return {false,false,blocked_,generation_,*e};}
    ++generation_;
    auto loaded=restore(image);if(!std::holds_alternative<Error>(loaded))return {true,false,false,generation_,{}};
    const auto error=std::get<Error>(loaded);
    if(!std::holds_alternative<Error>(restore(std::get<Image>(recovery))))return {false,true,false,generation_,error};
    blocked_=true;return {false,false,true,generation_,Error{ErrorCode::recoveryFailure,"Native load and recovery both failed. Execution is blocked; no rollback is guaranteed",true}};
}
bool History::push(Packet p){
    p.image.boundaryAudio.clear();
    const auto size=imageBytes(p);if(!count_||!size||size>limit_||!intact(p.image))return false;
    if(!items_.empty()&&(items_.back().metadata.identity!=p.metadata.identity||items_.back().image.frame>=p.image.frame))clear();
    while(!items_.empty()&&(items_.size()>=count_||bytes_>limit_-size)){bytes_-=imageBytes(items_.front());items_.pop_front();}
    bytes_+=size;items_.push_back(std::move(p));return true;
}
std::optional<Packet> History::before(std::uint64_t frame){
    while(!items_.empty()&&items_.back().image.frame>=frame){bytes_-=imageBytes(items_.back());items_.pop_back();}
    if(items_.empty())return {};auto p=std::move(items_.back());bytes_-=imageBytes(p);items_.pop_back();return p;
}
} // namespace mrr::savestate
