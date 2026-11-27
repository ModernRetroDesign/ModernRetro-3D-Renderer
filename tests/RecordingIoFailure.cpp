// SPDX-License-Identifier: MIT
// Disposable Windows recording-IO test translation unit. The included project
// AVI implementation is unchanged; only this executable's two file-call sites
// can return simulated failures. No OS hook, permission or production change.
#include "RecordingMetrics.hpp"
#include <ModernRetro3dRenderer/Recording.hpp>
#include "../src/project/ProjectIo.hpp"
#include <atomic>
#include <iostream>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
namespace {
enum class Fault {none,write,flush};
std::atomic<Fault> fault{Fault::none};
std::atomic<bool> triggered{};
BOOL WINAPI ownedRecordingWrite(HANDLE file,LPCVOID data,DWORD bytes,LPDWORD written,LPOVERLAPPED overlapped) {
    if(fault.load()==Fault::write&&bytes>=1024) {
        triggered=true;if(written)*written=0;SetLastError(ERROR_DISK_FULL);return FALSE;
    }
    return ::WriteFile(file,data,bytes,written,overlapped);
}
BOOL WINAPI ownedRecordingFlush(HANDLE file) {
    if(fault.load()==Fault::flush){triggered=true;SetLastError(ERROR_WRITE_FAULT);return FALSE;}
    return ::FlushFileBuffers(file);
}
}
#define WriteFile ownedRecordingWrite
#define FlushFileBuffers ownedRecordingFlush
#include "../src/presentation/Avi.cpp"
#undef FlushFileBuffers
#undef WriteFile

namespace {
void need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
}
int main(int argc,char** argv) {
    using namespace mrr;using namespace std::chrono_literals;
    if(argc!=2){std::cerr<<"Expected an explicit private work parent\n";return 2;}
    std::filesystem::path run;
    nlohmann::json report={{"format","mrr-private-startup-report"},{"version",1},
        {"case","M29 simulated recorder file-write and flush failures"},{"status","FAIL"},
        {"scope","Owned test process only. Simulated OS-return failures at AVI file IO, not an exhausted real disk or production OS hook."},
        {"nativeExecutionCalls",0},{"cases",nlohmann::json::array()}};
    try {
        auto parent=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(parent);project::safeRoot(parent);
        run=parent/("io-"+project::token());need(std::filesystem::create_directory(run),"New owned output required");
        for(const auto mode:{Fault::write,Fault::flush}) {
            fault=Fault::none;triggered=false;const std::string name=mode==Fault::write?"write":"flush";
            auto folder=run/name;need(std::filesystem::create_directory(folder),"New IO case required");
            recording::Options options;options.file=folder/"clip.avi";options.width=64;options.height=48;options.audio=false;
            RgbaImage image{64,48,std::vector<std::uint8_t>(64*48*4,255)};
            const auto original=image.rgba;recording::Statistics stats;
            {
                recording::Session session(options);fault=mode;
                need(session.video(image,recording::Clock::now(),1),"Initial real recorder video submission failed");
                session.stop();session.wait();stats=session.statistics();fault=Fault::none;
            } // Close the failed stage before measuring its retained bytes.
            nlohmann::json item={{"mode",name},{"triggered",triggered.load()},{"phase",unsigned(stats.phase)},
                {"simulatedWindowsError",mode==Fault::write?ERROR_DISK_FULL:ERROR_WRITE_FAULT},
                {"message",stats.message},{"finalFileExists",std::filesystem::exists(options.file)},
                {"metadataExists",std::filesystem::exists(options.file.string()+".session.json")},
                {"partialFiles",nlohmann::json::array()}};
            for(const auto& file:std::filesystem::directory_iterator(folder))if(file.path().extension()==".partial") {
                need(file.file_size()>0,"Closed partial stage is empty");
                item["partialFiles"].push_back({{"name",file.path().filename().generic_string()},{"bytes",file.file_size()},
                    {"sha256",project::fileSha256(file.path(),16*1024*1024)}});
            }
            report["cases"].push_back(item);
            need(triggered&&stats.phase==recording::Phase::failed,"Simulated IO failure was not reported as failure");
            need(stats.message==(mode==Fault::write?"Recording write failed":"Recording flush failed"),"Exact recorder IO failure differs");
            need(!std::filesystem::exists(options.file)&&!std::filesystem::exists(options.file.string()+".session.json"),
                "Failed IO published a final clip or success metadata");
            need(!item["partialFiles"].empty()&&image.rgba==original,"Failure lost partial evidence or changed source image");
        }
        report["status"]="PASS";
    }catch(const std::exception& error){fault=Fault::none;report["error"]=error.what();std::cerr<<error.what()<<'\n';}
    report["processMetrics"]=recording_tests::processMetrics();
    if(!run.empty()) {
        try{project::atomicJson(run,"result.private.json",report);std::cout<<(run/"result.private.json").generic_string()<<'\n';}
        catch(const std::exception& error){std::cerr<<"Evidence publication: "<<error.what()<<'\n';return 1;}
    }
    return report["status"]=="PASS"?0:1;
}
#endif
