// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/StateStore.hpp>
#include <ModernRetro3dRenderer/StatePublication.hpp>
#include <windows.h>
#include <chrono>
#include <fstream>
#include <future>

namespace {
using namespace mrr;
using namespace mrr::savestate;
template<class T>T value(Result<T> result){if(auto* e=std::get_if<Error>(&result))throw std::runtime_error(e->message);return std::get<T>(std::move(result));}
Identity identity(){return {"test","1","owned-test-revision","fixture",std::string(64,'a'),"owned-format1","fixture-config",std::string(64,'b')};}
Packet packet(unsigned counter=1){
    const std::uint8_t pixels[]{1,2,3,255};const auto video=VideoFrame{1,1,4,std::as_bytes(std::span(pixels)),counter,VideoBoundary::rendered};
    Image image;image.payload.assign(64,std::uint8_t(counter));image.adapter=publication(video);image.frame=counter;REQUIRE(seal(image));
    return {{identity(),1700000000000, counter,"","quick","Owned test only","fixture-profile"},std::move(image)};
}
struct Temporary {
    std::filesystem::path parent=std::filesystem::absolute(std::filesystem::temp_directory_path()).lexically_normal();
    std::filesystem::path path=parent/("mrr-state-tests-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Temporary(){if(path.parent_path()==parent&&path.filename().string().starts_with("mrr-state-tests-")){std::error_code ec;std::filesystem::remove_all(path,ec);}}
};
TEST_CASE("state container retains exact native payload and rejects every incompatible identity and damaged extent"){
    const auto source=packet();const auto bytes=value(encode(source));const auto restored=value(decode(bytes,identity()));
    CHECK(restored.image.payload==source.image.payload);CHECK(restored.image.adapter==source.image.adapter);CHECK(restored.metadata.frame==source.metadata.frame);
    for(const unsigned at:{0U,8U,12U,16U,24U,32U,96U,unsigned(bytes.size()-1)}){auto bad=bytes;bad[at]^=0x40;CHECK(std::holds_alternative<Error>(decode(bad,identity())));}
    for(const auto length:{0U,15U,95U,unsigned(bytes.size()-1)})CHECK(std::holds_alternative<Error>(decode(std::span(bytes).first(length),identity())));
    auto trailing=bytes;trailing.push_back(0);CHECK(std::holds_alternative<Error>(decode(trailing,identity())));
    for(unsigned field=0;field<8;++field){auto wrong=identity();std::string* values[]{&wrong.backend,&wrong.version,&wrong.revision,&wrong.system,&wrong.gameSha256,&wrong.compatibility,&wrong.configuration,&wrong.coreBinarySha256};(*values[field])[0]=field==4||field==7?'c':'x';CHECK(std::holds_alternative<Error>(decode(bytes,wrong)));}
    auto bad=source;bad.image.payload[0]^=1;CHECK(std::holds_alternative<Error>(encode(bad)));
    bad=source;bad.metadata.presentationProfile="C:/private/file";CHECK(std::holds_alternative<Error>(encode(bad)));
    bad=source;bad.metadata.description.assign(513,'x');CHECK(std::holds_alternative<Error>(encode(bad)));
}
TEST_CASE("private slots overwrite atomically retain one previous state and never touch battery data"){
    Temporary temp;const auto battery=temp.path/"battery";std::filesystem::create_directories(battery);{std::ofstream file(battery/"save.ram");file<<"private-original";}
    Store store(temp.path/"states",identity());
    CHECK(std::holds_alternative<Error>(store.read(0)));CHECK(value(store.list()).empty());
    value(store.write(0,packet(1)));value(store.write(1,packet(3)));value(store.write(0,packet(2)));
    CHECK(value(store.read(0)).metadata.frame==2);CHECK(value(store.read(1)).metadata.frame==3);
    auto slots=value(store.list());REQUIRE(slots.size()==2);CHECK(slots[0].backup);
    CHECK_THROWS(Store(temp.path/"states",identity()));
    const auto target=store.directory()/"quick.mrrstate";
    REQUIRE(SetFileAttributesW(target.c_str(),FILE_ATTRIBUTE_READONLY));CHECK(std::holds_alternative<Error>(store.write(0,packet(4))));
    REQUIRE(SetFileAttributesW(target.c_str(),FILE_ATTRIBUTE_NORMAL));CHECK(value(store.read(0)).metadata.frame==2);
    {std::fstream file(target,std::ios::binary|std::ios::in|std::ios::out);file.put('!');}
    CHECK(std::holds_alternative<Error>(store.read(0)));CHECK_FALSE(value(store.list())[0].warning.empty());
    CHECK(std::holds_alternative<Error>(store.write(0,packet(5))));value(store.remove(0));CHECK(value(store.list()).size()==1);
    CHECK(std::holds_alternative<Error>(store.write(100,packet())));
    std::ifstream file(battery/"save.ram");std::string original;file>>original;CHECK(original=="private-original");
    CHECK_THROWS(Store(temp.path/"source"/"states",identity(),temp.path/"source"));
    const auto checkout=temp.path/"checkout";std::filesystem::create_directories(checkout);
    {std::ofstream marker(checkout/".git");marker<<"gitdir: owned-test-marker";}
    CHECK_THROWS(Store(checkout/"private"/"states",identity()));
    CHECK_FALSE(std::filesystem::exists(checkout/"private"));
}
class FaultBackend final:public ICartridgeBackend,public IEmulatorSaveState {
 public:
    Image current=packet(1).image;unsigned saves{},loads{};bool failFirst{},failAlways{},failSave{},throwSave{},throwLoad{};
    Capabilities stateCapabilities()const override{return {true,true,"fixture1","test only"};}
    Result<Image> saveState()override{++saves;if(throwSave)throw std::runtime_error("test native save exception");if(failSave)return Error{ErrorCode::nativeFailure,"test save failed"};return current;}
    Result<> loadState(const Image& image)override{++loads;if(throwLoad)throw std::runtime_error("test native load exception");if(failAlways||(failFirst&&loads==1)){current=packet(99).image;return Error{ErrorCode::nativeFailure,"test partial load",true};}current=image;return {};}
    EmulatorResult<> initialize()override{return {};}
    void shutdown()noexcept override{}
    EmulatorResult<> loadGame(std::string_view)override{return {};}
    EmulatorResult<> loadRom(const std::filesystem::path&)override{return {};}
    EmulatorResult<> unloadGame()override{return {};}
    EmulatorResult<> reset()override{return {};}
    EmulatorResult<> stepFrame(StepMode)override{return {};}
    EmulatorResult<> setInput(InputState)override{return {};}
    SystemInformation systemInformation()const noexcept override{return {"fixture",60,1,Capability::none};}
    EmulatorResult<std::uint64_t> frameNumber()const noexcept override{return current.frame;}
    const CartridgeInfo* cartridge()const noexcept override{return nullptr;}
    bool paused()const noexcept override{return false;}
    bool selectSystem(std::string_view)noexcept override{return false;}
};
TEST_CASE("load transaction attempts genuine recovery and blocks unrecovered timelines without claiming atomic upstream load"){
    FaultBackend backend;Transaction transaction(backend);auto target=packet(2).image;
    auto wrongThread=std::async(std::launch::async,[&]{return transaction.load(target);}).get();CHECK(wrongThread.error->code==ErrorCode::wrongThread);CHECK(backend.saves==0);
    auto invalid=target;invalid.payload.pop_back();CHECK(transaction.load(invalid).error->code==ErrorCode::invalid);CHECK(backend.saves==0);
    backend.failFirst=true;auto recovered=transaction.load(target);CHECK_FALSE(recovered.loaded);CHECK(recovered.recovered);CHECK_FALSE(recovered.blocked);CHECK(backend.current.frame==1);CHECK(recovered.generation==1);
    auto loaded=transaction.load(target);CHECK(loaded.loaded);CHECK(backend.current.frame==2);CHECK(loaded.generation==2);
    backend.failAlways=true;auto failed=transaction.load(target);CHECK(failed.blocked);CHECK_FALSE(failed.recovered);const auto calls=backend.loads;CHECK(transaction.load(target).blocked);CHECK(backend.loads==calls);
    transaction.resetAfterNativeReset();CHECK_FALSE(transaction.blocked());backend.failAlways=false;CHECK(transaction.load(target).loaded);
    backend.throwLoad=true;CHECK(transaction.load(target).blocked);backend.throwLoad=false;transaction.resetAfterNativeReset();
    backend.throwSave=true;CHECK(transaction.load(target).blocked);
}
TEST_CASE("rewind foundation enforces byte count identity and branch bounds"){
    const auto one=packet(1);const auto size=one.image.payload.size()+one.image.adapter.size();History history(size*3,2);
    CHECK(history.push(packet(1)));CHECK(history.push(packet(2)));CHECK(history.push(packet(3)));CHECK(history.size()==2);CHECK(history.bytes()==size*2);
    auto prior=history.before(3);REQUIRE(prior);CHECK(prior->image.frame==2);CHECK(history.size()==0);
    History tooSmall(size-1,2);CHECK_FALSE(tooSmall.push(packet()));CHECK(tooSmall.bytes()==0);
    CHECK(history.push(packet(4)));auto different=packet(5);different.metadata.identity.gameSha256.assign(64,'c');CHECK(history.push(std::move(different)));CHECK(history.size()==1);
}
}
