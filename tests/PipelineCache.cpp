// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/PipelineCache.hpp>
#include "../src/project/ProjectIo.hpp"
#include <algorithm>
#include <fstream>
#include <cstring>
namespace {
using namespace mrr;
using namespace render_cache;
struct Fixture {
    std::filesystem::path root = std::filesystem::absolute("out/m28-cache-unit")/project::token();
    Identity id{"original-unit-app","original-renderer",project::sha256("shader set"),
                project::sha256("pipeline layouts"),0x10de,0x1234,600,0x00403000,{}};
    Store store{root/"cache"};
    Fixture() { id.uuid[0] = 39; std::filesystem::create_directories(root); }
    std::vector<std::uint8_t> payload(unsigned variant = 1) const {
        // Synthetic header fixture only. Never submitted to a Vulkan driver.
        std::vector<std::uint8_t> bytes(64);
        auto little = [&](unsigned offset, std::uint32_t n) {
            for (unsigned j = 0; j < 4; ++j) bytes[offset+j] = std::uint8_t(n >> (j*8));
        };
        little(0,32);little(4,1);little(8,id.vendor);little(12,id.device);
        std::copy(id.uuid.begin(),id.uuid.end(),bytes.begin()+16);bytes.back()=std::uint8_t(variant);
        return bytes;
    }
    std::filesystem::path index() const { return store.directory()/(Store::key(id)+".index.json"); }
    void saved(std::span<const std::uint8_t> bytes) const {
        const auto result=store.save(id,bytes);REQUIRE_MESSAGE(result.saved,result.reason);
    }
    std::filesystem::path current() const {
        auto j=project::Json::parse(project::readFile(index(),16384));
        return store.directory()/(Store::key(id)+"-"+j.at("current").get<std::string>()+".mrrvkcache");
    }
};
void replace(const std::filesystem::path &p, std::string_view bytes) {
    std::ofstream file(p,std::ios::binary|std::ios::trunc);file.write(bytes.data(),std::streamsize(bytes.size()));
    REQUIRE(bool(file));
}
}
TEST_CASE("renderer cache persists complete identities and preserves unrelated files") {
    Fixture f;
    CHECK(f.store.load(f.id).status=="missing");
    CHECK_FALSE(std::filesystem::exists(f.store.directory()));
    const auto data=f.payload();f.saved(data);
    Store reopened(f.store.directory());const auto read=reopened.load(f.id);
    CHECK(read.status=="compatible");CHECK(read.data==data);CHECK_FALSE(read.previous);
    const auto unchanged=reopened.save(f.id,data);CHECK(unchanged.saved);CHECK(unchanged.bytes==0);
    const auto unrelated=f.store.directory()/"user-notes.txt";
    project::writeNew(unrelated,"original protected notes");
    REQUIRE(f.store.clear().saved);CHECK(f.store.load(f.id).data.empty());
    CHECK(project::readFile(unrelated,1024)=="original protected notes");
}
TEST_CASE("invalid cache data cannot replace an earlier valid entry") {
    Fixture f;const auto good=f.payload();f.saved(good);
    const auto before=project::readFile(f.index(),16384);
    SUBCASE("native header mismatch") {auto bytes=good;bytes[16]^=1;CHECK_FALSE(f.store.save(f.id,bytes).saved);}
    SUBCASE("native header version") {auto bytes=good;bytes[4]=99;CHECK_FALSE(f.store.save(f.id,bytes).saved);}
    SUBCASE("payload allocation budget") {auto bytes=good;bytes.resize(Store::payloadLimit+1);CHECK_FALSE(f.store.save(f.id,bytes).saved);}
    SUBCASE("invalid shader identity") {auto id=f.id;id.shaders="untrusted/path";CHECK_FALSE(f.store.save(id,good).saved);}
    CHECK(project::readFile(f.index(),16384)==before);CHECK(f.store.load(f.id).data==good);
}
TEST_CASE("corrupt latest payload recovers the previous valid entry and can be rewritten") {
    Fixture f;const auto a=f.payload(1),b=f.payload(2);
    f.saved(a);f.saved(b);
    auto bytes=project::readFile(f.current(),Store::payloadLimit+16396);bytes.back()^=1;replace(f.current(),bytes);
    const auto recovered=f.store.load(f.id);REQUIRE(recovered.previous);CHECK(recovered.data==a);
    f.saved(b);CHECK(f.store.load(f.id).data==b);
    CHECK(std::ranges::any_of(std::filesystem::directory_iterator(f.store.directory()),[](const auto &e){return e.path().filename().string().starts_with("rejected-");}));
}
TEST_CASE("cache identity mismatches are refused before any driver can consume bytes") {
    Fixture f;f.saved(f.payload());
    auto other=f.id;
    SUBCASE("driver") {++other.driver;}
    SUBCASE("device") {++other.device;}
    SUBCASE("UUID") {other.uuid[4]^=1;}
    SUBCASE("shader set") {other.shaders=project::sha256("changed shaders");}
    SUBCASE("layout") {other.layout=project::sha256("changed layouts");}
    SUBCASE("build") {other.applicationBuild="another build";}
    REQUIRE(other!=f.id);
    const auto newKey=Store::key(other);
    auto pointers=project::Json::parse(project::readFile(f.index(),16384));
    const auto digest=pointers.at("current").get<std::string>();
    std::filesystem::copy_file(f.index(),f.store.directory()/(newKey+".index.json"));
    std::filesystem::copy_file(f.current(),f.store.directory()/(newKey+"-"+digest+".mrrvkcache"));
    const auto loaded=f.store.load(other);CHECK(loaded.data.empty());CHECK(loaded.status=="rejected");
    CHECK(f.store.load(f.id).data==f.payload());
}
TEST_CASE("foreign directories and corrupt length metadata fail closed without altering user data") {
    Fixture f;std::filesystem::create_directories(f.store.directory());
    auto note=f.store.directory()/"existing-user-file.txt";project::writeNew(note,"keep this");
    CHECK_FALSE(f.store.save(f.id,f.payload()).saved);CHECK_FALSE(f.store.clear().saved);
    CHECK(project::readFile(note,1024)=="keep this");
    Fixture owned;owned.saved(owned.payload());
    auto bytes=project::readFile(owned.current(),Store::payloadLimit+16396);
    std::memset(bytes.data()+8,255,4);replace(owned.current(),bytes);
    CHECK(owned.store.load(owned.id).data.empty());CHECK(owned.store.load(owned.id).status=="rejected");
}
