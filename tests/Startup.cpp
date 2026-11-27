// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/Startup.hpp>
#include "../src/project/ProjectIo.hpp"
using namespace mrr;
TEST_CASE("startup phases distinguish first API presentation and retain failure evidence") {
    startup::Timeline t;t.reset("owned fixture");
    {startup::Scope phase("configuration",t);}
    try {startup::Scope phase("fixture error",t);throw std::runtime_error("original failure");}
    catch(const std::exception &) {}
    auto before=t.report();CHECK_FALSE(before["firstPresentationObserved"].get<bool>());
    t.mark("first frame submission");t.mark("first present API return");
    const auto first=t.report()["markers"]["first present API return"];
    t.mark("first present API return");CHECK(t.report()["markers"]["first present API return"]==first);
    {startup::Scope phase("cache shutdown write",t);}
    auto result=t.report();REQUIRE(result["intervals"].size()==3);
    CHECK_FALSE(result["intervals"][0]["failed"].get<bool>());
    CHECK(result["intervals"][1]["failed"].get<bool>());
    CHECK(result["intervals"][2]["afterFirstPresent"].get<bool>());
    CHECK(result["intervals"][0]["beginMs"].get<double>()>=0);
    CHECK(result["markers"]["first frame submission"].get<double>()<=first.get<double>());
}
TEST_CASE("startup diagnostics are bounded and exports never overwrite prior evidence") {
    startup::Timeline t;t.reset("original test");
    for(unsigned n=0;n<200;++n) {startup::Scope phase("bounded fixture",t);}
    REQUIRE(t.report()["intervals"].size()==128);CHECK(t.report()["droppedDiagnostics"]==72);
    t.note("phase state",{{"catalog","not executed; lazy loading retained"}});
    auto root=std::filesystem::absolute("out/m28-startup-unit")/project::token();std::filesystem::create_directories(root);
    auto file=root/"startup.json";CHECK_NOTHROW(t.exportNew(file));
    const auto prior=project::readFile(file,1024*1024);CHECK_THROWS(t.exportNew(file));
    CHECK(project::readFile(file,1024*1024)==prior);
    t.reset("second controlled epoch");CHECK(t.report()["intervals"].empty());
    CHECK_FALSE(t.report()["firstPresentationObserved"].get<bool>());
}
