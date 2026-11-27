// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "PrivateSaveStore.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <chrono>
#include <fstream>
#include <iterator>
#include <system_error>

namespace {
struct Owned {
    std::filesystem::path parent=std::filesystem::temp_directory_path();
    std::filesystem::path root=parent/("mrr-save-store-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Owned(){REQUIRE(std::filesystem::create_directory(root));}
    ~Owned(){std::error_code ec;if(root.parent_path()==parent&&root.filename().string().starts_with("mrr-save-store-test-")&&!std::filesystem::is_symlink(root,ec))std::filesystem::remove_all(root,ec);}
};
const std::string identity(64,'a');
std::vector<std::uint8_t> read(const std::filesystem::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
void write(const std::filesystem::path& p,const std::vector<std::uint8_t>& b){std::ofstream out(p,std::ios::binary);out.write(reinterpret_cast<const char*>(b.data()),b.size());REQUIRE(out.good());}
}
TEST_CASE("private saves reload exactly, retain previous files and reject concurrent writers"){
    Owned owned;std::vector<std::uint8_t> first(8192,0x31),second=first;second[3]=0x72;
    std::filesystem::path directory;
    {
        mrr::PrivateSaveStore store(owned.root,"snes",identity,"save.ram",8192);directory=store.directory();
        CHECK_FALSE(store.read());CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"snes",identity,"save.ram",8192));
        store.commit(first);REQUIRE(store.read());CHECK(*store.read()==first);
        const auto unchanged=std::filesystem::last_write_time(directory/"save.ram");store.commit(first);CHECK(std::filesystem::last_write_time(directory/"save.ram")==unchanged);
        store.commit(second);CHECK(read(directory/"save.ram")==second);
        unsigned backups{};for(const auto& p:std::filesystem::directory_iterator(directory))if(p.path().filename().string().find(".save-backup-")!=std::string::npos){++backups;CHECK(read(p.path())==first);}CHECK(backups==1);
        CHECK_THROWS(store.commit(std::span(second).first(8)));CHECK(read(directory/"save.ram")==second);
        mrr::PrivateSaveStore separate(owned.root,"n64",identity,"save.eeprom",512);CHECK_FALSE(separate.read());
    }
    mrr::PrivateSaveStore reloaded(owned.root,"snes",identity,"save.ram",8192);CHECK(*reloaded.read()==second);
}
TEST_CASE("malformed imports and external edits are preserved rather than overwritten"){
    Owned owned;const auto directory=owned.root/"ares"/"n64"/identity;
    std::vector<std::uint8_t> first(32768,0x19),external(32768,0x83);
    {mrr::PrivateSaveStore s(owned.root,"n64",identity,"save.ram",32768);s.commit(first);write(directory/"save.ram",external);CHECK_THROWS(s.commit(first));CHECK(read(directory/"save.ram")==external);}
    {mrr::PrivateSaveStore s(owned.root,"n64",identity,"save.ram",32768);CHECK(*s.read()==external);}
    write(directory/"save.ram",std::vector<std::uint8_t>(12,0x55));
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"n64",identity,"save.ram",32768));CHECK(read(directory/"save.ram").size()==12);
    write(directory/"save.ram",first);CHECK_NOTHROW(mrr::PrivateSaveStore(owned.root,"n64",identity,"save.ram",32768));
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"snes","../outside","save.ram",8192));
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"snes",identity,"../outside",8192));
}
TEST_CASE("failed atomic replacement retains current save and can be retried"){
    Owned owned;mrr::PrivateSaveStore store(owned.root,"n64",identity,"save.flash",128*1024);
    std::vector<std::uint8_t> first(128*1024,0x61),second(128*1024,0x92);store.commit(first);
    const auto file=store.directory()/"save.flash";
    HANDLE lease=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);REQUIRE(lease!=INVALID_HANDLE_VALUE);
    CHECK_THROWS(store.commit(second));CHECK(read(file)==first);CloseHandle(lease);
    store.commit(second);CHECK(read(file)==second);
    for(const auto& p:std::filesystem::directory_iterator(store.directory()))CHECK(p.path().filename().string().find(".save-tmp-")==std::string::npos);
}

TEST_CASE("common store isolates backend system game and device and restores only its own backups") {
    Owned owned;const std::string otherIdentity(64,'b');
    std::vector<std::uint8_t> first(8192,0x26),second(8192,0x27);
    mrr::PrivateSaveStore gb(owned.root,"sameboy","gameboy",identity,"battery.sav",8192);
    CHECK_FALSE(gb.metadata().initialized);CHECK(gb.metadata().kind==mrr::ProgressKind::battery);
    gb.commit(first);const auto backup=gb.backup();gb.commit(second);
    CHECK(gb.metadata().initialized);CHECK(gb.metadata().lastCheckpoint.has_value());
    CHECK(gb.metadata().backups.size()==2);gb.restoreBackup(backup);CHECK(*gb.read()==first);
    CHECK_THROWS(gb.restoreBackup("../battery.sav.save-backup-foreign"));
    CHECK_THROWS(gb.restoreBackup("save.ram.save-backup-foreign"));CHECK(*gb.read()==first);
    mrr::PrivateSaveStore cgb(owned.root,"sameboy","gameboy-color",identity,"battery.sav",8192);
    mrr::PrivateSaveStore other(owned.root,"sameboy","gameboy",otherIdentity,"battery.sav",8192);
    mrr::PrivateSaveStore snes(owned.root,"ares","snes",identity,"save.ram",8192);
    CHECK_FALSE(cgb.read());CHECK_FALSE(other.read());CHECK_FALSE(snes.read());
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"sameboy","gameboy",identity,"save.ram",8192));
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"ares","snes",identity,"battery.sav",8192));
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"sameboy","../outside",identity,"battery.sav",8192));
}

TEST_CASE("corrupt-size private backup and read-only destination retain the current device") {
    Owned owned;mrr::PrivateSaveStore store(owned.root,"sameboy","gameboy",identity,"battery.sav",8192);
    const std::vector<std::uint8_t> first(8192,0x31),second(8192,0x32);store.commit(first);
    const auto backup=store.backup();write(store.directory()/backup,{1,2,3});
    CHECK_THROWS(store.restoreBackup(backup));CHECK(*store.read()==first);
    const auto file=store.directory()/"battery.sav";REQUIRE(SetFileAttributesW(file.c_str(),FILE_ATTRIBUTE_READONLY));
    CHECK_THROWS(store.commit(second));CHECK(read(file)==first);
    REQUIRE(SetFileAttributesW(file.c_str(),FILE_ATTRIBUTE_NORMAL));store.commit(second);CHECK(*store.read()==second);
}
TEST_CASE("explicit offline recovery preserves a damaged current file and restores a valid owned backup") {
    Owned owned;std::filesystem::path file;std::string backup;
    const std::vector<std::uint8_t> original(8192,0x61),damaged{0x71,0x72,0x73};
    {mrr::PrivateSaveStore store(owned.root,"sameboy","gameboy",identity,"battery.sav",8192);
     store.commit(original);backup=store.backup();file=store.directory()/"battery.sav";}
    write(file,damaged);
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"sameboy","gameboy",identity,"battery.sav",8192));
    {mrr::PrivateSaveStore recover(owned.root,"sameboy","gameboy",identity,"battery.sav",8192,mrr::ProgressOpen::recovery);
     CHECK_FALSE(recover.metadata().initialized);CHECK_THROWS(recover.read());CHECK(read(file)==damaged);
     recover.restoreBackup(backup);CHECK(*recover.read()==original);
     bool preserved{};for(const auto& name:recover.metadata().backups)if(read(recover.directory()/name)==damaged)preserved=true;
     CHECK(preserved);}
    mrr::PrivateSaveStore reopened(owned.root,"sameboy","gameboy",identity,"battery.sav",8192);CHECK(*reopened.read()==original);
}
TEST_CASE("injected storage-full and publication failure preserve prior progress and permit retry") {
    Owned owned;mrr::PrivateSaveStore store(owned.root,"sameboy","gameboy",identity,"battery.sav",8192);
    const std::vector<std::uint8_t> first(8192,0x61),second(8192,0x62);store.commit(first);
    for(const auto phase:{"before-save-stage","before-save-publish"}){
        store.observeTransactions([&](std::string_view at){if(at==phase)throw std::system_error(ERROR_DISK_FULL,std::system_category(),"Injected host storage failure");});
        CHECK_THROWS(store.commit(second));CHECK(*store.read()==first);
        for(const auto& entry:std::filesystem::directory_iterator(store.directory()))CHECK(entry.path().filename().string().find(".save-tmp-")==std::string::npos);
    }
    store.observeTransactions({});store.commit(second);CHECK(*store.read()==second);
}
TEST_CASE("hard-linked native save payloads are rejected without changing either name") {
    Owned owned;std::filesystem::path file;
    const std::vector<std::uint8_t> bytes(8192,0x26);
    {mrr::PrivateSaveStore store(owned.root,"sameboy","gameboy",identity,"battery.sav",8192);store.commit(bytes);file=store.directory()/"battery.sav";}
    const auto alias=owned.root/"owned-alias.dat";REQUIRE(CreateHardLinkW(alias.c_str(),file.c_str(),nullptr));
    CHECK_THROWS(mrr::PrivateSaveStore(owned.root,"sameboy","gameboy",identity,"battery.sav",8192));
    CHECK(read(file)==bytes);CHECK(read(alias)==bytes);
}
