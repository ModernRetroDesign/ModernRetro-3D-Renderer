// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <chrono>
#include <fstream>
#include <iostream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
// clang-format off
#include <windows.h>
#include <psapi.h>
// clang-format on
#endif
using namespace mrr::project;
int main(int argc, char **argv) {
    try {
        if (argc != 2)
            return 2;
        const auto base = std::filesystem::absolute(argv[1]);
        std::filesystem::create_directories(base);
        safeRoot(base);
        const auto root = base / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        std::filesystem::create_directory(root);
        Json costs = Json::object();
        auto measured = [&](const char *name, const auto &action) {
            auto start = std::chrono::steady_clock::now();
            action();
            costs[name] =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        };
        auto disk = [](const Path &p) {
            std::uint64_t n{};
            for (const auto &e : std::filesystem::recursive_directory_iterator(p))
                if (e.is_regular_file())
                    n += e.file_size();
            return n;
        };
        Document d;
        d.id = "large-original-project";
        d.name = "Synthetic many-component IO benchmark";
        d.creator = "ModernRetro3dRenderer tests";
        d.target = {
            "nes-ntsc", "ares", "v148", "0aafd85789215e84e1e43415c07d4c88461b7899", {std::string(64, 'a')}};
        Rights rights{"ModernRetro3dRenderer tests",
                      "MIT",
                      "Original generated benchmark data",
                      "ModernRetro3dRenderer contributors",
                      {},
                      true,
                      true,
                      true};
        auto s = Session::create(root / "project", d);
        std::map<std::string, File> files;
        std::vector<Component> components;
        measured("import-16mib-shared-data-and-200-documents", [&] {
            for (unsigned i = 0; i < 8; ++i) {
                const auto bytes =
                    Json{{"originalSyntheticPayload", std::string(2 * 1024 * 1024, char('a' + i))}}.dump();
                files["data/owned-" + std::to_string(i) + ".json"] = s->vault().put(bytes, rights);
            }
            for (unsigned i = 0; i < 200; ++i) {
                const auto doc = "metadata/component-" + std::to_string(i) + ".json";
                files[doc] = s->vault().put(Json{{"original", true}, {"index", i}}.dump(), rights);
                components.push_back({"component-" + std::to_string(i),
                                      "metadata",
                                      doc,
                                      {doc, "data/owned-" + std::to_string(i % 8) + ".json"},
                                      {},
                                      {"metadata/component-" + std::to_string(i)}});
            }
            s->edit("Large composition", [&](Document &next) {
                next.files = files;
                next.components = components;
            });
        });
        measured("manual-save", [&] { s->save(); });
        const auto saved = s->document();
        const auto before = disk(root / "project");
        measured("dirty-autosave", [&] {
            s->edit("Unsaved generation", [](Document &next) { next.name = "Unsaved large project"; });
            s->autosave();
        });
        unsigned hashes{};
        Operation unchanged;
        unchanged.progress = [&](auto phase, unsigned, unsigned) { hashes += phase == "hash"; };
        measured("unchanged-autosave", [&] { s->autosave(unchanged); });
        if (hashes)
            throw std::runtime_error("Unchanged autosave rehashed media");
        measured("retention-12-checkpoints", [&] {
            for (unsigned i = 0; i < 12; ++i) {
                s->edit("Retained generation",
                        [&](Document &next) { next.name = "Generation " + std::to_string(i); });
                s->autosave();
            }
        });
        const auto after = disk(root / "project");
        s.reset();
        measured("open-and-recovery-validation", [&] { s = Session::open(root / "project"); });
        if (s->recovery().candidates.size() != 8)
            throw std::runtime_error("Recovery retention bound");
        measured("recover-working-document", [&] { s->recover(s->recovery().candidates.back()); });
        measured("independent-save-as", [&] {
            auto copy = s->saveAs(root / "save-as");
            copy->close(Close::save);
        });
        Package package;
        package.project = s->document();
        measured("complete-export-and-dependency-validation",
                 [&] { exportPackage(s->vault(), package, root / "package"); });
        measured("complete-package-integrity-validation",
                 [&] { static_cast<void>(inspectPackage(root / "package")); });
        measured("clean-project-import", [&] {
            auto imported = importPackage(root / "package", root / "imported");
            imported->close(Close::save);
        });
        std::filesystem::create_directory(root / "registry");
        std::unique_ptr<Registry> registry;
        measured("open-empty-registry", [&] { registry = std::make_unique<Registry>(root / "registry"); });
        auto change=[&](PackageChange requested){
            auto transaction=registry->stage(requested);
            registry->commit(*transaction);
            registry->acknowledge(*transaction,package.project.target);
            registry->cleanup(*transaction);
        };
        measured("install-disabled", [&] { change({PackageAction::install,root/"package"}); });
        measured("enable-and-stage-validated-view", [&] { change({PackageAction::enabled,{},package.project.id,{},true}); });
        measured("prepare-active-view", [&] { change({PackageAction::apply}); });
        measured("registry-integrity-validation", [&] {
            if (!registry->validate().ok())
                throw std::runtime_error("Registry integrity");
        });
        measured("1000-cached-conflict-queries", [&] {
            for (unsigned i = 0; i < 1000; ++i)
                static_cast<void>(registry->conflicts());
        });
        registry.reset();
        measured("reopen-registry", [&] { registry = std::make_unique<Registry>(root / "registry"); });
        measured("uninstall-owned-exclusive-data", [&] { change({PackageAction::uninstall,{},package.project.id}); });
        if (!std::filesystem::exists(root / "project/head.json"))
            throw std::runtime_error("Source project lost");
        s->close(Close::save);
        Json memory = Json::object();
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS_EX counters{};
        counters.cb = sizeof(counters);
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                                 sizeof(counters)))
            memory = {{"peakWorkingSetBytes", counters.PeakWorkingSetSize},
                      {"peakProcessCommitBytes", counters.PeakPagefileUsage}};
#endif
        Json report{
            {"format", "mrr-project-performance"},
            {"version", 1},
            {"scope",
             "Synthetic 200-component metadata/reference IO workload; 208 files, eight shared original 2 MiB "
             "data documents. Not native-game, GPU or movie-throughput qualification."},
            {"components", 200},
            {"registryInterface","stage/commit/acknowledge/cleanup; same filesystem transaction API as the UI"},
            {"files", files.size()},
            {"milliseconds", costs},
            {"memory", memory},
            {"projectBytesBeforeAutosaves", before},
            {"projectBytesAfter13Autosaves", after},
            {"autosaveDiskGrowthBytes", after - before},
            {"unchangedAutosaveHashCalls", hashes},
            {"recoverableGenerations", 8},
            {"fixtureTotalDiskBytes", disk(root)}};
        atomicJson(root, "report.json", report);
        std::cout << report.dump(2) << '\n';
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
