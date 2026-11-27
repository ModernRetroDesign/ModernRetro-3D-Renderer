// SPDX-License-Identifier: MIT
#include "PerformanceWorkspace.hpp"
#include <ModernRetro3dRenderer/Startup.hpp>
#include <imgui.h>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif
namespace mrr {
void PerformanceWorkspace::rendered(const RenderTimings &t,double total) {
    if(!recording)return;
    for(auto [name,value]:{std::pair{"input poll",frame.input},{"emulator incl handoff",frame.emulation},{"snapshot copy",frame.snapshot},{"graphics extraction",frame.extraction},{"decode",frame.decoding},{"scene",frame.scene},{"animation",frame.animation},{"snapshot age to render",frame.snapshotAge},{"render call incl present",total},{"fence wait",t.fenceWait},{"image acquire",t.acquire},{"command recording",t.recording},{"queue submit",t.submission},{"present call",t.presentation},{"advanced preparation",t.preparation}})history.add(name,value);
    if(t.frame)history.add("GPU prior completed frame",*t.frame);
}
void PerformanceWorkspace::draw(IRenderer &renderer) {
    // The same recorder is available to runtime and offline presentation sessions.
    if(ImGui::IsKeyPressed(ImGuiKey_F12,false)){visible=!visible;recording=visible;}
    if(!visible)return;
    ImGui::SetNextWindowSize({680,540},ImGuiCond_FirstUseEver);
    if(ImGui::Begin("Performance (F12)",&visible)) {
        ImGui::Checkbox("Record bounded history",&recording);ImGui::SameLine();if(ImGui::Button("Clear"))history.clear();
        ImGui::Text("Source frame %llu | steps this update %llu | snapshots at most 2",static_cast<unsigned long long>(frame.sourceFrame),static_cast<unsigned long long>(frame.steps));
        ImGui::Text("Catch-up backlog %.2f frames | discarded wall time %.2f ms",frame.backlogFrames,frame.discardedWallMilliseconds);
        ImGui::TextWrapped("Input poll -> emulator -> copied snapshot -> scene -> GPU submission -> present call. Display scanout and input-to-photon latency are unavailable. GPU timings describe the previous completed frame.");
        const auto r=renderer.resourceStatistics();const auto t=renderer.renderTimings();
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS_EX process{};process.cb=sizeof(process);
        if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&process),sizeof(process)))
            ImGui::Text("Process working set %.2f MiB | private commit %.2f MiB",process.WorkingSetSize/1048576.,process.PrivateUsage/1048576.);
#endif
        ImGui::Text("Meshes %u / %.2f MiB | textures %u / %.2f MiB",r.meshes,r.meshBytes/1048576.,r.textures,r.textureBytes/1048576.);
        ImGui::Text("Uploads mesh %llu texture %llu | texture updates %llu",(unsigned long long)r.meshUploads,(unsigned long long)r.textureUploads,(unsigned long long)r.textureUpdates);
        ImGui::Text("Targets %.2f MiB | advanced records %u | submitted draws %u | instances %u",t.targetBytes/1048576.,t.draws,t.submittedDraws,t.instances);
        ImGui::Text("Material descriptors %u / reuse hits %u | indexed triangles %llu",t.materialDescriptors,t.materialReuses,(unsigned long long)t.submittedTriangles);
        ImGui::Text("UI %.3f ms / text %.3f ms | %u batched draws / %u quads / %u glyphs",t.uiPreparation,t.textLayout,t.uiDraws,t.uiQuads,t.uiGlyphs);
        if(t.uiFallback)ImGui::TextWrapped("Native UI fallback: %s",t.uiDiagnostic.c_str());
        ImGui::Text("Text cache hits %llu / misses %llu | sprites %u draws / %u instances / %u culled",(unsigned long long)t.textCacheHits,(unsigned long long)t.textCacheMisses,t.spriteDraws,t.spriteInstances,t.spriteCulled);
        for(auto [name,value]:{std::pair{"GPU shadow",t.shadow},{"GPU opaque incl lighting",t.opaque},{"GPU transparent",t.transparent},{"GPU post",t.post}})if(value)ImGui::Text("%s %.4f ms",name,*value);
        if(ImGui::BeginTable("stage times",7,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg)) {
            for(auto n:{"Stage (ms)","Samples","Mean","Median","P95","P99","Peak"})ImGui::TableSetupColumn(n);ImGui::TableHeadersRow();
            for(auto &name:history.names()){auto s=history.statistics(name);ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(name.c_str());ImGui::TableNextColumn();ImGui::Text("%u",unsigned(s.count));for(auto v:{s.mean,s.median,s.p95,s.p99,s.maximum}){ImGui::TableNextColumn();ImGui::Text("%.4f",v);}}ImGui::EndTable();
        }
        if(ImGui::Button("Export local performance window")){try{std::filesystem::create_directories("test-results/performance");history.exportJson("test-results/performance/window.json",renderer.deviceName());}catch(const std::exception &e){ImGui::TextUnformatted(e.what());}}
        ImGui::SeparatorText("Renderer startup and compiled pipeline cache");
        const auto cache=renderer.pipelineCacheStatistics();
        ImGui::TextWrapped("Cache: %s — %s",cache.status.c_str(),cache.reason.c_str());
        ImGui::Text("Validated %llu bytes | accepted %llu | stored %llu",(unsigned long long)cache.candidateBytes,(unsigned long long)cache.acceptedBytes,(unsigned long long)cache.storedBytes);
        ImGui::Text("Cache load %.3f ms | pipeline creation %.3f ms (%u pipelines) | shader selection %.3f ms",cache.loadMilliseconds,cache.pipelineMilliseconds,cache.pipelines,cache.shaderMilliseconds);
        ImGui::TextWrapped("Initial cache data acceptance is not a driver-reported hit or a guaranteed speedup. Cache clearing takes effect on disk and prevents this session from saving it again.");
        if(ImGui::Button("Clear saved renderer cache"))renderer.clearPipelineCache();
        if(ImGui::Button("Export private startup timeline"))try {
            std::filesystem::create_directories("test-results/performance");
            const auto unique=std::chrono::steady_clock::now().time_since_epoch().count();
            startup::timeline().exportNew(std::filesystem::path("test-results/performance")/("startup-"+std::to_string(unique)+".json"));
            benchmarkMessage_="Saved a new private startup report; existing reports retained";
        }catch(const std::exception &e){benchmarkMessage_=e.what();}
        ImGui::SeparatorText("Benchmark reports");
        if(ImGui::Button("Refresh local benchmarks")) {
            reports_.clear();selectedReport_=0;
            try {for(const auto &base:{std::filesystem::path("test-results/milestone19"),std::filesystem::path("test-results/performance"),std::filesystem::path("performance")}) {
                if(!std::filesystem::is_directory(base))continue;const auto root=std::filesystem::weakly_canonical(base);unsigned scanned{};
                for(std::filesystem::recursive_directory_iterator it(base),end;it!=end&&scanned++<2048&&reports_.size()<128;++it){
                    const auto resolved=std::filesystem::weakly_canonical(it->path());const auto relative=resolved.lexically_relative(root);
                    if(it->is_symlink()||relative.empty()||*relative.begin()==".."){if(it->is_directory())it.disable_recursion_pending();continue;}
                    const auto name=it->path().filename().string();if(it->is_regular_file()&&it->path().extension()==".json"&&(name.starts_with("run-")||name=="fixtures.json"))reports_.push_back(it->path());
                }
            }}catch(const std::exception &e){benchmarkMessage_=e.what();}
        }
        if(!reports_.empty()) {
            if(ImGui::BeginCombo("Recorded benchmark",reports_[selectedReport_].generic_string().c_str())){for(unsigned i=0;i<reports_.size();++i)if(ImGui::Selectable(reports_[i].generic_string().c_str(),int(i)==selectedReport_))selectedReport_=int(i);ImGui::EndCombo();}
            if(ImGui::Button("Inspect selected results"))try {
                const auto path=reports_[selectedReport_];if(std::filesystem::file_size(path)>1024*1024)throw std::runtime_error("Benchmark report exceeds budget");
                std::ifstream input(path);unsigned nodes{};auto j=nlohmann::json::parse(input,[&](int depth,auto,auto &){if(depth>32||++nodes>10000)throw std::runtime_error("Benchmark report structure budget");return true;});
                if(j.at("format")!="mrr-performance-benchmark"||j.at("version")!=1||j.at("workloads").size()>16)throw std::runtime_error("Unsupported benchmark report");
                std::ostringstream text;text<<j.at("device").get<std::string>().substr(0,120)<<" / "<<j.at("build")<<" / "<<j.at("resolution")<<"\n";
                for(auto &[name,w]:j.at("workloads").items())text<<name.substr(0,80)<<": update "<<w.at("update").at("median")<<" ms, render "<<w.at("renderCall").at("median")<<" ms, GPU "<<w.at("GPU").at("median")<<" ms\n";
                benchmarkSummary_=text.str();benchmarkMessage_.clear();
            }catch(const std::exception &e){benchmarkMessage_=e.what();}
            ImGui::SameLine();if(ImGui::Button("Export selected benchmark"))try{const auto path=reports_[selectedReport_];if(std::filesystem::file_size(path)>1024*1024)throw std::runtime_error("Benchmark report exceeds budget");std::filesystem::create_directories("test-results/performance");const std::filesystem::path target="test-results/performance/selected-benchmark.json";if(std::filesystem::weakly_canonical(path)!=std::filesystem::weakly_canonical(target))std::filesystem::copy_file(path,target,std::filesystem::copy_options::overwrite_existing);benchmarkMessage_="Saved locally; original report retained";}catch(const std::exception &e){benchmarkMessage_=e.what();}
        }
        if(!benchmarkSummary_.empty())ImGui::TextUnformatted(benchmarkSummary_.c_str());if(!benchmarkMessage_.empty())ImGui::TextWrapped("%s",benchmarkMessage_.c_str());
        ImGui::TextWrapped("Benchmark: use --performance-benchmark OUTPUT.json with --benchmark-frames, --benchmark-objects and optional --benchmark-seconds. Existing compatibility runner supplies native/retail measurements. Process commit/RSS and driver VRAM are distinct from the resource bytes shown here.");
    }ImGui::End();
}
}
