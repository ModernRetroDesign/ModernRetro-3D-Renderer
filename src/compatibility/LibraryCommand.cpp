// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <charconv>
#include <iostream>
#include <windows.h>

namespace mrr::compatibility
{
using namespace detail;
namespace
{
struct Handle
{
    HANDLE value{};
    ~Handle()
    {
        if (value && value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }
    operator HANDLE() const
    {
        return value;
    }
};
std::wstring quote(std::wstring_view value)
{
    std::wstring out = L"\"";
    unsigned slashes{};
    for (auto c : value)
    {
        if (c == L'\\')
        {
            ++slashes;
            continue;
        }
        if (c == L'\"')
        {
            out.append(slashes * 2 + 1, L'\\');
            out += c;
        }
        else
        {
            out.append(slashes, L'\\');
            out += c;
        }
        slashes = 0;
    }
    out.append(slashes * 2, L'\\');
    out += L'\"';
    return out;
}
std::string launch(const std::filesystem::path &exe, const std::vector<std::filesystem::path> &args,
                   const std::filesystem::path &log, unsigned timeout,unsigned memoryMiB,const std::function<bool()> &cancel)
{
    std::wstring command = quote(exe.wstring());
    for (const auto &a : args)
        command += L" " + quote(a.wstring());
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    Handle output{CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &security, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr)};
    demand(output.value != INVALID_HANDLE_VALUE, "Cannot create local batch process log");
    Handle job{CreateJobObjectW(nullptr, nullptr)};
    demand(bool(job.value), "Cannot create isolated emulator job");
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    limits.ProcessMemoryLimit=SIZE_T(memoryMiB)*1024*1024;
    demand(SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)),
           "Cannot bound emulator job lifetime");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    startup.hStdOutput = output;
    startup.hStdError = output;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    demand(CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                          nullptr, nullptr, &startup, &process),
           "Cannot launch isolated compatibility runner");
    Handle handle{process.hProcess}, thread{process.hThread};
    if (!AssignProcessToJobObject(job, handle))
    {
        TerminateProcess(handle, 2);
        WaitForSingleObject(handle, 5000);
        throw std::runtime_error("Cannot isolate emulator process");
    }
    demand(ResumeThread(thread) != DWORD(-1), "Cannot start isolated emulator process");
    const auto start = std::chrono::steady_clock::now();
    for (;;)
    {
        const auto wait = WaitForSingleObject(handle, 50);
        if (wait == WAIT_OBJECT_0)
        {
            DWORD code{};
            demand(GetExitCodeProcess(handle, &code), "Cannot read emulator exit status");
            return "exit-" + std::to_string(code);
        }
        demand(wait == WAIT_TIMEOUT, "Emulator wait failed");
        const bool stopped = cancel && cancel();
        if (stopped || std::chrono::steady_clock::now() - start > std::chrono::seconds(timeout))
        {
            TerminateJobObject(job, stopped ? 3 : 124);
            WaitForSingleObject(handle, 5000);
            return stopped ? "cancelled" : "timeout";
        }
    }
}
unsigned number(std::string_view text, unsigned minimum, unsigned maximum)
{
    unsigned value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    demand(error == std::errc{} && end == text.data() + text.size() && value >= minimum && value <= maximum,
           "Invalid bounded library option");
    return value;
}
std::vector<std::string> split(std::string_view text)
{
    std::vector<std::string> out;
    while (!text.empty())
    {
        const auto p = text.find(',');
        out.emplace_back(text.substr(0, p));
        if (p == text.npos)
            break;
        text.remove_prefix(p + 1);
    }
    return out;
}
std::filesystem::path currentExecutable()
{
    wchar_t path[32768]{};
    const auto n = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    demand(n && n < std::size(path), "Executable identity unavailable");
    auto exe = std::filesystem::path(path).parent_path() / "mrr_compatibility_runner.exe";
    demand(std::filesystem::is_regular_file(exe), "Batch testing requires the sibling compatibility runner");
    return exe;
}
} // namespace
int runLibraryCommand(std::span<const std::string_view> args, const std::function<bool()> &cancelled)
{
    LibraryOptions o;
    std::filesystem::path output = "test-results/milestone14", catalog, firmware,draftOutput="profiles/generated";
    bool scanOnly{}, resume{}, run{};
    unsigned timeout = 90, warmup = 600, repeat = 2;
    bool profileAnalysis{};
    unsigned maximumGames=90,memoryMiB=2048,analysisFrames=32,analysisMemoryBytes=512;
    std::vector<std::string> systems = {"nes-ntsc", "nes-pal", "snes", "genesis", "gba", "n64", "ps1"}, hashes;
    std::set<std::string_view> seen;
    for (std::size_t i = 0; i < args.size(); ++i)
    {
        const auto a = args[i];
        demand(seen.insert(a).second, "Duplicate library option");
        const auto value = [&]() {
            demand(i + 1 < args.size(), "Missing library argument");
            return args[++i];
        };
        if (a == "--library")
            o.root = std::filesystem::u8path(value());
        else if (a == "--profiles")
            o.profiles = std::filesystem::u8path(value());
        else if (a == "--output")
            output = std::filesystem::u8path(value());
        else if (a == "--catalog")
            catalog = std::filesystem::u8path(value());
        else if (a == "--firmware-root")
            firmware = std::filesystem::u8path(value());
        else if (a == "--systems")
            systems = split(value());
        else if (a == "--hashes")
            hashes = split(value());
        else if (a == "--max-games-per-system")
            o.maximumPerSystem = number(value(), 1, 10);
        else if (a == "--timeout")
            timeout = number(value(), 1, 600);
        else if (a == "--warmup")
            warmup = number(value(), 0, 3000);
        else if (a == "--repeat")
            repeat = number(value(), 1, 16);
        else if(a=="--profile-analysis")profileAnalysis=true;
        else if(a=="--profile-output")draftOutput=std::filesystem::u8path(value());
        else if(a=="--max-games")maximumGames=number(value(),1,90);
        else if(a=="--process-memory-mib")memoryMiB=number(value(),256,8192);
        else if(a=="--analysis-frames")analysisFrames=number(value(),2,128);
        else if(a=="--analysis-memory-bytes")analysisMemoryBytes=number(value(),0,4096);
        else if (a == "--scan-only")
            scanOnly = true;
        else if (a == "--run")
            run = true;
        else if (a == "--resume")
            resume = true;
        else
            throw std::runtime_error("Unknown library argument: " + std::string(a));
    }
    demand(scanOnly != run, "Select --scan-only or --run; commercial batches "
                            "require explicit bounded execution");
    demand(!o.root.empty() || !catalog.empty(), "Select --library PATH or --catalog FILE");
    for (const auto &s : systems)
        demand(identifier(s), "Invalid system selector");
    for (const auto &h : hashes)
        demand(digest(h), "Invalid exact-content hash selector");
    if (o.profiles.empty())
        o.profiles = "profiles";
    LibraryCatalog next;
    if (!catalog.empty())
        next = LibraryCatalog::parse(analysis::readLocalJson(catalog, 16 * 1024 * 1024, 2000000));
    else
    {
        next = discoverLibrary(o, cancelled, [](unsigned n) {
            if (n % 250 == 0)
                std::cout << "Library: " << n << " files inspected\n" << std::flush;
        });
        const auto previous = output / "catalog.private.json";
        if (std::filesystem::is_regular_file(previous))
            retainMissing(next, LibraryCatalog::parse(analysis::readLocalJson(previous, 16 * 1024 * 1024, 2000000)));
    }
    // Output is a workspace/local artifact location, never the source library.
    // A wholly nonexistent relative path can remain relative after
    // weakly_canonical. Resolve its base before comparing it to the library.
    demand(!output.empty(), "Output path is required");
    const auto absolute = std::filesystem::weakly_canonical(std::filesystem::absolute(output)),
               source = std::filesystem::weakly_canonical(next.root);
    const auto relative = absolute.lexically_relative(source);
    demand(!relative.empty() && *relative.begin() == "..", "Output must be outside the source game library");
    if (run)
        for (auto &e : next.entries)
            if (e.available && (!std::filesystem::is_regular_file(e.path)))
            {
                e.available = false;
                e.executable = false;
                e.status = "unavailable";
            }
    std::filesystem::create_directories(output);
    const auto save = [&] {
        analysis::writeLocalJson(output, "catalog.private.json", next.serialize(true), 2000000);
        analysis::writeLocalJson(output, "catalog.sanitized.json", next.serialize(false), 2000000);
    };
    save();
    std::cout << "Library scan: " << next.files << " files, " << next.hashed << " hashed, " << next.duplicates
              << " duplicates; " << next.entries.size() << " retained records\n";
    if (next.cancelled)
        return 3;
    if (scanOnly)
        return 0;
    auto selected = selectLibraryGames(next, systems, o.maximumPerSystem);
    if (!hashes.empty())
    {
        selected.clear();
        std::map<std::string, unsigned> count;
        for (std::size_t i = 0; i < next.entries.size(); ++i)
        {
            const auto &e = next.entries[i];
            if (std::ranges::find(hashes, e.sha256) != hashes.end() && e.available && e.executable && !e.member &&
                e.duplicateOf.empty() && count[e.system]++ < o.maximumPerSystem)
                selected.push_back(i);
        }
    }
    demand(!selected.empty(), "No safely executable games match this bounded selection");
    if(selected.size()>maximumGames)selected.resize(maximumGames);
    demand(selected.size() <= 90, "Batch exceeds the cross-system game budget");
    const auto exe = currentExecutable();
    Database database;
    if (std::filesystem::is_regular_file(output / "database.json"))
        database = Database::parse(analysis::readLocalJson(output / "database.json"));
    else if (std::filesystem::is_regular_file(o.profiles.parent_path() / "compatibility/database.json"))
        database = Database::parse(analysis::readLocalJson(o.profiles.parent_path() / "compatibility/database.json"));
    Json results = Json::array();
    unsigned failed{}, completed{};
    bool stopped{};
    for (const auto index : selected)
    {
        auto &e = next.entries[index];
        if (cancelled && cancelled())
        {
            stopped = true;
            break;
        }
        const auto id = e.sha256;
        const auto root = output / "runs" / e.system / id;
        std::filesystem::create_directories(root);
        auto m = libraryScenario(e, warmup, repeat);
        if(profileAnalysis&&analysisMemoryBytes) {
            ProfileManager manager(o.profiles);
            for(const auto& entry:manager.discover())if(entry.type=="system"&&entry.id==e.system&&entry.error.empty()) {
                const auto system=parseJson(analysis::readLocalJson(entry.path));
                if(!system.at("memoryRegions").empty()) {
                    const auto& region=system.at("memoryRegions")[0];
                    m.memory.push_back({region.at("id").get<std::string>(),0,std::min<std::uint64_t>(analysisMemoryBytes,region.at("size").get<std::uint64_t>()),{}});
                }break;
            }
        }
        const auto manifest = root / "scenario.json";
        const auto status = root / "batch-status.json";
        const auto expected = m.serialize();
        std::string conditions = expected;
        conditions+=std::to_string(profileAnalysis)+"/"+std::to_string(analysisFrames)+"/"+std::to_string(analysisMemoryBytes)+"/"+
            std::to_string(memoryMiB)+"/"+std::filesystem::absolute(draftOutput).generic_string();
        conditions += fileSha256(exe, 128 * 1024 * 1024, cancelled);
        const auto binary = exe.parent_path() / (e.backend == "ares" ? "mrr_ares_native.dll" : "libsameboy.dll");
        conditions += fileSha256(binary, 128 * 1024 * 1024, cancelled);
        for (const auto &dir : {"systems", "games"})
        {
            const auto folder = o.profiles / dir;
            if (std::filesystem::is_directory(folder))
            {
                std::vector<std::filesystem::path> files;
                for (const auto &file : std::filesystem::directory_iterator(folder))
                    if (file.is_regular_file() && file.path().extension() == ".json")
                        files.push_back(file.path());
                std::sort(files.begin(), files.end());
                for (const auto &file : files)
                    conditions += fileSha256(file, 1024 * 1024, cancelled);
            }
        }
        if (!firmware.empty() && (e.system == "gba" || e.system == "ps1"))
        {
            const auto file = firmware / (e.system == "ps1" ? "PSX_3.0(A).bin" : "GBA_bios.rom");
            if (std::filesystem::is_regular_file(file))
                conditions += fileSha256(file, 512 * 1024, cancelled);
        }
        const auto preconditions =
            cartridgeSha256({reinterpret_cast<const std::uint8_t *>(conditions.data()), conditions.size()}).value();
        if (resume && std::filesystem::is_regular_file(status) && std::filesystem::is_regular_file(manifest))
        {
            const auto old = parseJson(analysis::readLocalJson(status));
            if (analysis::readLocalJson(manifest) == expected && old.value("completed", false) &&
                old.value("preconditions", std::string{}) == preconditions && std::filesystem::is_regular_file(e.path))
            {
                const auto actual = e.format == "cue" ? inspectCue(e.path, cancelled).sha256
                                                      : fileSha256(e.path, o.maximumFileBytes, cancelled);
                if (actual == e.sha256)
                {
                    const auto run = old.value("run", std::string{});
                    const bool safeRun = !run.empty() && run.size() <= 128 &&
                        run.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos;
                    bool reusable = false;
                    if (safeRun && std::filesystem::is_regular_file(root / "reports" / run / "report.json"))
                    {
                        try
                        {
                            const auto report = Report::parse(analysis::readLocalJson(root / "reports" / run / "report.json"));
                            reusable = report.id == run && report.sha256 == e.sha256 && report.system == e.system &&
                                unsigned(report.outcome) == old.value("outcome", 0u);
                            if(reusable&&profileAnalysis) {
                                const auto analysisFile=root/"reports"/run/"profile-analysis.json";
                                reusable=std::filesystem::is_regular_file(analysisFile)&&
                                    std::filesystem::is_regular_file(draftOutput/run/"draft.json");
                            }
                            if (reusable)
                                e.status = std::string(name(report.outcome));
                        }
                        catch (const std::exception &) {} // Invalid evidence requires a new execution.
                    }
                    if (reusable)
                    {
                        results.push_back(old);
                        ++completed;
                        if (old.value("process", std::string{}) != "exit-0")
                            ++failed;
                        continue;
                    }
                }
            }
        }
        analysis::writeLocalJson(root, "scenario.json", expected);
        std::set<std::filesystem::path> existingReports;
        if (std::filesystem::is_directory(root / "reports"))
            for (const auto &entry : std::filesystem::directory_iterator(root / "reports"))
                existingReports.insert(entry.path());
        std::vector<std::filesystem::path> arguments = {
            "--manifest", manifest,        "--rom", e.path, "--profiles", std::filesystem::absolute(o.profiles),
            "--output",   root / "reports"};
        if (!firmware.empty())
        {
            arguments.emplace_back("--firmware-root");
            arguments.push_back(std::filesystem::absolute(firmware));
        }
        if(profileAnalysis)arguments.insert(arguments.end(),{"--profile-analysis","--profile-output",std::filesystem::absolute(draftOutput),
            "--analysis-frames",std::to_string(analysisFrames),"--analysis-memory-bytes",std::to_string(analysisMemoryBytes)});
        std::string result;
        try
        {
            result = launch(exe, arguments, root / "process.private.log", timeout,memoryMiB,cancelled);
        }
        catch (const std::exception &)
        {
            result = "launch-failed";
        }
        const bool done = result != "cancelled" && result != "timeout" && result != "launch-failed";
        Json row = {
            {"system", e.system}, {"sha256", e.sha256}, {"title", e.title}, {"process", result}, {"completed", done}};
        row["preconditions"] = preconditions;
        e.status = result;
        const auto reports = root / "reports";
        std::filesystem::file_time_type latest{};
        if (std::filesystem::is_directory(reports))
            for (const auto &dir : std::filesystem::directory_iterator(reports))
                if (!existingReports.contains(dir.path()) && dir.is_directory() &&
                    std::filesystem::is_regular_file(dir.path() / "report.json"))
                {
                    const auto report = Report::parse(analysis::readLocalJson(dir.path() / "report.json"));
                    const auto time = std::filesystem::last_write_time(dir.path() / "report.json");
                    if (report.sha256 == e.sha256 && (row.find("run") == row.end() || time > latest))
                    {
                        latest = time;
                        row["outcome"] = unsigned(report.outcome);
                        row["executed"] = report.executed;
                        row["planned"] = report.planned;
                        row["run"] = report.id;
                        if(profileAnalysis) {
                            const auto file=dir.path()/"profile-analysis.json";
                            row["profileAnalysis"]=std::filesystem::is_regular_file(file)?"recorded":"unavailable";
                            if(std::filesystem::is_regular_file(file)) {
                                const auto analyzed=parseJson(analysis::readLocalJson(file));row["profileAnalysis"]=analyzed.value("status",std::string("draft-generated"));
                            }
                        }
                        e.status = std::string(name(report.outcome));
                        updateCompatibility(database, report);
                    }
                }
        row["completed"] = done && row.contains("run");
        if (!row["completed"].get<bool>() && result == "exit-0")
            e.status = "incomplete-no-report";
        analysis::writeLocalJson(output, "database.json", database.serialize());
        analysis::writeLocalJson(root, "batch-status.json", row.dump(2));
        results.push_back(row);
        save();
        if (row["completed"].get<bool>())
            ++completed;
        if (result != "exit-0" || !row["completed"].get<bool>())
            ++failed;
        std::cout << e.system << " / " << e.title << ": " << result << " (" << completed << "/" << selected.size()
                  << ")\n"
                  << std::flush;
        analysis::writeLocalJson(output, "batch-summary.json",
                                 Json{{"format", "mrr-commercial-batch"},
                                      {"version", 1},
                                      {"selected", selected.size()},
                                      {"completed", completed},
                                      {"failed", failed},
                                      {"runs", results}}
                                     .dump(2));
        if (result == "cancelled")
        {
            stopped = true;
            break;
        }
    }
    save(); // Also persist statuses restored by a resume-only batch.
    analysis::writeLocalJson(output, "batch-summary.json",
                             Json{{"format", "mrr-commercial-batch"},
                                  {"version", 1},
                                  {"selected", selected.size()},
                                  {"completed", completed},
                                  {"failed", failed},
                                  {"cancelled", stopped},
                                  {"runs", results}}
                                 .dump(2));
    return stopped ? 3 : failed ? 1 : 0;
}
} // namespace mrr::compatibility
