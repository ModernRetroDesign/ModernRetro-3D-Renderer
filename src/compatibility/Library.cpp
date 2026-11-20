// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <fstream>
#include <regex>
#include <windows.h>
// clang-format off
#include <bcrypt.h>
// clang-format on

namespace mrr::compatibility
{
using namespace detail;
namespace
{
std::string utf8(const std::filesystem::path &p)
{
    const auto s = p.u8string();
    return {s.begin(), s.end()};
}
std::string lower(std::string s)
{
    for (auto &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string title(std::span<const std::uint8_t> h, unsigned pos, unsigned length)
{
    std::string s;
    for (unsigned i = pos; i < h.size() && i < pos + length; ++i)
    {
        if (h[i] < 32 || h[i] > 126)
            break;
        s += char(h[i]);
    }
    while (!s.empty() && s.back() == ' ')
        s.pop_back();
    return s;
}
bool under(const std::filesystem::path &root, const std::filesystem::path &p)
{
    const auto r = std::filesystem::weakly_canonical(root), q = std::filesystem::weakly_canonical(p);
    auto a = r.begin(), b = q.begin();
    for (; a != r.end(); ++a, ++b)
        if (b == q.end() || lower(utf8(*a)) != lower(utf8(*b)))
            return false;
    return true;
}
void inspect(LibraryEntry &e)
{
    std::ifstream file(e.path, std::ios::binary);
    std::vector<std::uint8_t> h(std::size_t(std::min<std::uint64_t>(e.bytes, 0x10200)));
    demand(bool(file.read(reinterpret_cast<char *>(h.data()), std::streamsize(h.size()))), "Content header unreadable");
    const auto at = [&](unsigned p, std::string_view s) {
        return p <= h.size() && s.size() <= h.size() - p && std::ranges::equal(std::span(h).subspan(p, s.size()), s);
    };
    const auto ext = lower(utf8(e.path.extension()));
    e.title = utf8(e.path.stem());
    e.revisionGroup = lower(std::regex_replace(e.title, std::regex(" *\\([^)]*\\)"), ""));
    e.format = "unknown";
    if (at(0x100, "SEGA 32X") || ext == ".32x")
    {
        e.system = "unsupported-32x";
        e.format = "32x";
        e.status = "unsupported";
        e.issues.push_back("32X content shares a Sega header but requires an unsupported add-on; it is not a Genesis "
                           "compatibility result");
        return;
    }
    const auto classification = classifyCartridge(h, e.bytes);
    if (const auto *f = std::get_if<CartridgeFormat>(&classification))
    {
        e.executable = true;
        e.backend = "ares";
        switch (*f)
        {
        case CartridgeFormat::ines: {
            const auto layout = nesLayout(h, e.bytes);
            const bool pal = layout && layout->nes20 ? (h[12] & 3) == 1 : (h[9] & 1) != 0;
            e.system = pal ? "nes-pal" : "nes-ntsc";
            e.format = "ines";
            e.region = pal ? "PAL header" : "NTSC/multi-region header";
            if (!layout)
                e.issues.push_back("NES mapper/submapper or layout is not supported by "
                                   "the current adapter");
            break;
        }
        case CartridgeFormat::gameBoy:
            e.system = h[0x143] & 0x80 ? "gameboy-color" : "gameboy";
            e.backend = "sameboy";
            e.format = "gb";
            e.headerTitle = title(h, 0x134, h[0x143] & 0x80 ? 15 : 16);
            e.revision = std::to_string(h[0x14c]);
            e.region = h[0x14a] ? "international" : "Japan";
            break;
        case CartridgeFormat::masterSystem:
            e.system = "master-system";
            e.format = "sms";
            break;
        case CartridgeFormat::megaDrive:
            e.system = "genesis";
            e.format = "md";
            e.headerTitle = title(h, 0x150, 48);
            e.region = title(h, 0x1f0, 16);
            e.revision = title(h, 0x180, 14);
            break;
        case CartridgeFormat::snes: {
            e.system = "snes";
            e.format = "sfc";
            const auto layout = snesLayout(h, e.bytes);
            const unsigned p = layout ? layout->header : 0x7fc0;
            e.headerTitle = title(h, p, 21);
            if (p + 32 < h.size())
            {
                e.revision = std::to_string(h[p + 27]);
                e.region = "header code " + std::to_string(h[p + 25]);
            }
            break;
        }
        case CartridgeFormat::gba:
            e.system = "gba";
            e.format = "gba";
            e.headerTitle = title(h, 0xa0, 12);
            e.revision = std::to_string(h[0xbc]);
            e.region = "game-code " + title(h, 0xac, 4);
            break;
        case CartridgeFormat::n64:
            e.system = "n64";
            e.format = "z64";
            e.headerTitle = title(h, 0x20, 20);
            e.revision = std::to_string(h[0x3f]);
            e.region = "country " + title(h, 0x3e, 1);
            break;
        case CartridgeFormat::psxExecutable:
            e.system = "ps1";
            e.format = "psx-exe";
            break;
        }
    }
    else if (at(0, "MComprHD"))
    {
        e.format = "chd";
        e.system = lower(utf8(e.path.parent_path())).find("playstation") != std::string::npos ? "ps1" : "disc-unknown";
        e.issues.push_back("CHD container identified; this adapter has no retail-disc loader. "
                           "Container hash is not a decoded-disc identity.");
    }
    else if (ext == ".cue" || ext == ".m3u")
    {
        e.format = ext.substr(1);
        e.system = "disc-unknown";
        e.issues.push_back("Disc descriptor; members and system require validation");
    }
    else if (at(0, "PK\003\004") || at(0, "7z\274\257\047\034") || at(0, "Rar!"))
    {
        e.format = "archive";
        e.issues.push_back("Archive identified; extraction is disabled. Select an "
                           "unpacked local game; no archive content was executed.");
    }
    else
    {
        e.issues.push_back("Unsupported or ambiguous content header; "
                           "filename/extension is not authoritative");
    }
    if (!e.executable)
        e.status = "unsupported";
    if (e.system == "n64")
        e.issues.push_back("Retail N64 boot/microcode may be unsupported; "
                           "discovery does not establish execution");
    if (e.system == "gba")
        e.issues.push_back("Retail GBA requires explicit user-supplied BIOS configuration");
}
Json entryJson(const LibraryEntry &e, bool paths)
{
    Json j = {{"id", e.id},
              {"system", e.system},
              {"title", e.title},
              {"headerTitle", e.headerTitle},
              {"region", e.region},
              {"revision", e.revision},
              {"sha256", e.sha256},
              {"contentFormat", e.format},
              {"backend", e.backend},
              {"profile", e.profile},
              {"status", e.status},
              {"duplicateOf", e.duplicateOf},
              {"revisionGroup", e.revisionGroup},
              {"bytes", e.bytes},
              {"available", e.available},
              {"executable", e.executable},
              {"member", e.member},
              {"issues", e.issues}};
    if (paths)
    {
        j["path"] = utf8(e.path);
        j["members"] = Json::array();
        for (const auto &p : e.members)
            j["members"].push_back(utf8(p));
    }
    return j;
}
} // namespace
std::string fileSha256(const std::filesystem::path &path, std::uint64_t maximum, const std::function<bool()> &cancel)
{
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    demand(size <= maximum, "File exceeds configured hash budget");
    struct Hash
    {
        BCRYPT_ALG_HANDLE algorithm{};
        BCRYPT_HASH_HANDLE hash{};
        ~Hash()
        {
            if (hash)
                BCryptDestroyHash(hash);
            if (algorithm)
                BCryptCloseAlgorithmProvider(algorithm, 0);
        }
    } h;
    demand(BCryptOpenAlgorithmProvider(&h.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
               BCryptCreateHash(h.algorithm, &h.hash, nullptr, 0, nullptr, 0, 0) >= 0,
           "SHA-256 initialization failed");
    std::ifstream f(path, std::ios::binary);
    demand(bool(f), "File unreadable");
    std::vector<unsigned char> bytes(64 * 1024);
    std::uint64_t total{};
    while (f)
    {
        if (cancel && cancel())
            throw std::runtime_error("Library scan cancelled");
        f.read(reinterpret_cast<char *>(bytes.data()), bytes.size());
        const auto count = f.gcount();
        if (count)
        {
            total += count;
            demand(total <= maximum && BCryptHashData(h.hash, bytes.data(), ULONG(count), 0) >= 0,
                   "SHA-256 read/budget failure");
        }
    }
    demand(!f.bad() && total == size && std::filesystem::file_size(path) == size &&
               std::filesystem::last_write_time(path) == time,
           "File changed during hashing");
    std::array<unsigned char, 32> digest{};
    demand(BCryptFinishHash(h.hash, digest.data(), digest.size(), 0) >= 0, "SHA-256 finalization failed");
    std::string out;
    constexpr char digits[] = "0123456789abcdef";
    for (auto b : digest)
    {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}
DiscSet inspectCue(const std::filesystem::path &cue, const std::function<bool()> &cancel)
{
    demand(lower(utf8(cue.extension())) == ".cue" && std::filesystem::file_size(cue) <= 1024 * 1024,
           "Expected bounded CUE descriptor");
    std::ifstream f(cue);
    std::string line;
    DiscSet set;
    Json identity = Json::array();
    identity.push_back(fileSha256(cue, 1024 * 1024, cancel));
    unsigned tracks{};
    while (std::getline(f, line))
    {
        std::smatch m;
        if (std::regex_search(line, m, std::regex("^\\s*FILE\\s+\"([^\"]+)\"\\s+BINARY\\s*$", std::regex::icase)))
        {
            const auto relative = std::filesystem::u8path(m[1].str());
            demand(!relative.is_absolute() && !relative.has_root_name() &&
                       under(cue.parent_path(), cue.parent_path() / relative),
                   "Unsafe disc member path");
            const auto path = std::filesystem::canonical(cue.parent_path() / relative);
            demand(std::filesystem::is_regular_file(path) &&
                       !(GetFileAttributesW((cue.parent_path() / relative).c_str()) & FILE_ATTRIBUTE_REPARSE_POINT),
                   "Missing or linked disc member");
            if (std::ranges::find(set.members, path) != set.members.end())
                continue;
            const auto size = std::filesystem::file_size(path);
            set.bytes += size;
            demand(set.members.size() < 99 && size && size % 2352 == 0 && set.bytes <= 1024ULL * 1024 * 1024,
                   "Disc track size/count budget or sector layout unsupported");
            identity.push_back(Json{{"bytes", size}, {"sha256", fileSha256(path, 1024ULL * 1024 * 1024, cancel)}});
            set.members.push_back(path);
        }
        else if (std::regex_search(line, m, std::regex("^\\s*FILE\\b", std::regex::icase)))
            throw std::runtime_error("Only quoted BINARY disc files are supported");
        if (std::regex_search(line, m,
                              std::regex("^\\s*TRACK\\s+[0-9]+\\s+(MODE[12]/2352|AUDIO)\\s*$", std::regex::icase)))
            ++tracks;
        else if (std::regex_search(line, m, std::regex("^\\s*TRACK\\b", std::regex::icase)))
            throw std::runtime_error("Unsupported disc sector format");
    }
    demand(!set.members.empty() && tracks && tracks <= 99, "Incomplete CUE disc set");
    const auto text = identity.dump();
    const auto hash = cartridgeSha256({reinterpret_cast<const std::uint8_t *>(text.data()), text.size()});
    demand(bool(hash), "Disc-set hash unavailable");
    set.sha256 = *hash;
    return set;
}
LibraryCatalog discoverLibrary(const LibraryOptions &o, const std::function<bool()> &cancel,
                               const std::function<void(unsigned)> &progress)
{
    demand(std::filesystem::is_directory(o.root), "Configured commercial game library directory does not exist or is "
                                                  "not accessible");
    demand(o.maximumFiles && o.maximumFiles <= 12000, "Invalid discovery file limit");
    LibraryCatalog c;
    c.root = std::filesystem::canonical(o.root);
    std::vector<std::filesystem::path> paths;
    const auto flags = std::filesystem::directory_options::skip_permission_denied;
    for (std::filesystem::recursive_directory_iterator it(c.root, flags), end; it != end; ++it)
    {
        if (cancel && cancel())
        {
            c.cancelled = true;
            break;
        }
        const auto p = it->path();
        const bool link = it->is_symlink() || (GetFileAttributesW(p.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT);
        if (it->is_directory() && (link || !o.recursive || lower(utf8(p.filename())) == "bios"))
        {
            it.disable_recursion_pending();
            continue;
        }
        if (link || !it->is_regular_file())
            continue;
        if (paths.size() == o.maximumFiles)
        {
            c.truncated = true;
            break;
        }
        paths.push_back(p);
    }
    std::sort(paths.begin(), paths.end());
    c.files = unsigned(paths.size());
    std::map<std::string, std::string> hashes;
    ProfileManager manager(o.profiles);
    for (const auto &p : paths)
    {
        if (cancel && cancel())
        {
            c.cancelled = true;
            break;
        }
        LibraryEntry e;
        e.path = p;
        try
        {
            e.bytes = std::filesystem::file_size(p);
            e.sha256 = fileSha256(p, o.maximumFileBytes, cancel);
            ++c.hashed;
            e.id = "local-" + e.sha256.substr(0, 32);
            inspect(e);
            if (auto old = hashes.find(e.sha256); old != hashes.end())
            {
                e.duplicateOf = old->second;
                ++c.duplicates;
            }
            else
                hashes[e.sha256] = e.id;
            if (e.executable)
            {
                try
                {
                    if (auto game = manager.matchRom(e.system, e.backend, e.sha256, {}))
                        e.profile = game->id;
                }
                catch (const std::exception &)
                {
                    e.issues.push_back("Profile catalog unavailable or invalid");
                }
            }
        }
        catch (const std::exception &)
        {
            if (cancel && cancel())
            {
                c.cancelled = true;
                break;
            }
            e.title = utf8(p.stem());
            e.status = "blocked";
            e.issues.push_back("File unreadable, changed or exceeded the configured "
                               "content/hash budget");
        }
        c.entries.push_back(std::move(e));
        if (progress)
            progress(unsigned(c.entries.size()));
    }
    // Resolve descriptors without following absolute paths, links or traversal
    // outside the library. Tracks remain cataloged but are not separate games.
    for (auto &e : c.entries)
        if (e.format == "cue" || e.format == "m3u")
        {
            if (e.bytes > 1024 * 1024)
            {
                e.issues.push_back("Descriptor exceeds 1 MiB budget");
                continue;
            }
            std::ifstream f(e.path);
            std::string line;
            unsigned count{};
            while (std::getline(f, line) && ++count <= 4096)
            {
                std::string name;
                if (e.format == "cue")
                {
                    std::smatch m;
                    if (std::regex_search(line, m, std::regex("^\\s*FILE\\s+\"([^\"]+)\"", std::regex::icase)))
                        name = m[1];
                }
                else if (!line.empty() && line[0] != '#')
                    name = line;
                if (!name.empty() && name.back() == '\r')
                    name.pop_back();
                if (name.empty())
                    continue;
                const auto relative = std::filesystem::u8path(name);
                if (relative.is_absolute() || !under(c.root, e.path.parent_path() / relative))
                {
                    e.issues.push_back("Unsafe descriptor member path rejected");
                    continue;
                }
                auto p = std::filesystem::weakly_canonical(e.path.parent_path() / relative);
                const auto it = std::ranges::find(c.entries, p, &LibraryEntry::path);
                if (it == c.entries.end())
                {
                    e.issues.push_back("Descriptor member missing or not safely discovered");
                    continue;
                }
                e.members.push_back(p);
                it->member = true;
            }
            if (e.members.empty())
                e.issues.push_back("Descriptor contains no available supported members");
            if (e.format == "cue")
                try
                {
                    const auto set = inspectCue(e.path, cancel);
                    e.sha256 = set.sha256;
                    e.id = "local-" + e.sha256.substr(0, 32);
                    e.members = set.members;
                    std::ifstream track(set.members.front(), std::ios::binary);
                    std::array<char, 2352 * 8> sectors{};
                    track.read(sectors.data(), sectors.size());
                    const std::string_view text(sectors.data(), std::size_t(track.gcount()));
                    if (text.find("Sony Computer Entertainment") != text.npos)
                    {
                        e.system = "ps1";
                        e.backend = "ares";
                        e.executable = true;
                        e.status = "not-tested";
                        e.issues.clear();
                        e.issues.push_back("CUE and complete track hashes identify this "
                                           "disc set; explicit local PS1 BIOS required");
                        e.region = text.find("Amer") != text.npos   ? "NTSC-U"
                                   : text.find("Euro") != text.npos ? "PAL"
                                                                    : "NTSC-J/unknown";
                        if (e.region != "NTSC-U")
                        {
                            e.executable = false;
                            e.status = "unsupported";
                            e.issues.push_back("This retail bridge currently selects NTSC-U "
                                               "firmware/model only");
                        }
                    }
                    else
                        e.issues.push_back("Disc license/system signature unrecognized; "
                                           "not classified from filename");
                }
                catch (const std::exception &)
                {
                    e.status = "blocked";
                    e.executable = false;
                    e.issues.push_back("Invalid, missing, unsafe or unsupported CUE disc set");
                }
        }
    // Descriptor identities include every referenced track. Recompute duplicate
    // flags after grouping rather than treating descriptor-only hashes as games.
    hashes.clear();
    c.duplicates = 0;
    for (auto &e : c.entries)
        if (!e.sha256.empty())
        {
            e.duplicateOf.clear();
            if (auto old = hashes.find(e.sha256); old != hashes.end())
            {
                e.duplicateOf = old->second;
                ++c.duplicates;
            }
            else
                hashes[e.sha256] = e.id;
        }
    return c;
}
std::string LibraryCatalog::serialize(bool paths) const
{
    Json entriesJson = Json::array();
    for (const auto &e : entries)
        entriesJson.push_back(entryJson(e, paths));
    Json j = {{"format", "mrr-local-game-library"},
              {"version", 1},
              {"files", files},
              {"hashed", hashed},
              {"duplicates", duplicates},
              {"cancelled", cancelled},
              {"truncated", truncated},
              {"issues", issues},
              {"entries", entriesJson}};
    if (paths)
        j["root"] = utf8(root);
    return j.dump(2);
}
LibraryCatalog LibraryCatalog::parse(std::string_view s)
{
    auto j = parseJson(s, 16 * 1024 * 1024, 2000000);
    demand(j.at("format") == "mrr-local-game-library" && j.at("version") == 1 && j.at("entries").size() <= 24000,
           "Invalid library catalog");
    LibraryCatalog c;
    c.root = std::filesystem::u8path(j.value("root", std::string{}));
    c.files = u32(j.at("files"));
    c.hashed = u32(j.at("hashed"));
    c.duplicates = u32(j.at("duplicates"));
    demand(c.files <= 12000 && c.hashed <= c.files && c.duplicates <= c.hashed, "Invalid library resource counters");
    c.cancelled = j.at("cancelled");
    c.truncated = j.at("truncated");
    c.issues = j.at("issues").get<std::vector<std::string>>();
    for (const auto &v : j.at("entries"))
    {
        LibraryEntry e;
        e.id = v.at("id");
        e.system = v.at("system");
        e.title = v.at("title");
        e.headerTitle = v.at("headerTitle");
        e.region = v.at("region");
        e.revision = v.at("revision");
        e.sha256 = v.at("sha256");
        e.format = v.at("contentFormat");
        e.backend = v.at("backend");
        e.profile = v.at("profile");
        e.status = v.at("status");
        e.duplicateOf = v.at("duplicateOf");
        e.revisionGroup = v.at("revisionGroup");
        e.bytes = v.at("bytes");
        e.available = v.at("available");
        e.executable = v.at("executable");
        e.member = v.at("member");
        e.issues = v.at("issues").get<std::vector<std::string>>();
        e.path = std::filesystem::u8path(v.value("path", std::string{}));
        for (const auto &p : v.value("members", Json::array()))
            e.members.push_back(std::filesystem::u8path(p.get<std::string>()));
        c.entries.push_back(std::move(e));
    }
    return c;
}
void retainMissing(LibraryCatalog &next, const LibraryCatalog &old)
{
    for (auto e : old.entries)
        if (std::ranges::none_of(next.entries, [&](const auto &n) { return n.sha256 == e.sha256 && n.path == e.path; }))
        {
            e.available = false;
            e.executable = false;
            e.status = "unavailable";
            next.entries.push_back(std::move(e));
        }
}
std::vector<std::size_t> selectLibraryGames(const LibraryCatalog &c, std::span<const std::string> systems,
                                            unsigned maximum)
{
    demand(maximum && maximum <= 10, "Game selection is bounded to 1–10 per system");
    std::vector<std::size_t> out;
    std::map<std::string, unsigned> counts;
    for (std::size_t i = 0; i < c.entries.size(); ++i)
    {
        const auto &e = c.entries[i];
        if (e.available && e.executable && !e.member && e.duplicateOf.empty() &&
            (systems.empty() || std::ranges::find(systems, e.system) != systems.end()) && counts[e.system] < maximum)
        {
            out.push_back(i);
            ++counts[e.system];
        }
    }
    return out;
}
Manifest libraryScenario(const LibraryEntry &e, unsigned warmup, unsigned repeat)
{
    demand(e.available && e.executable && digest(e.sha256), "Game content is not executable/identified");
    Manifest m;
    m.id = "commercial-" + e.sha256.substr(0, 24);
    m.title = e.title;
    m.system = e.system;
    m.sha256 = e.sha256;
    m.backend = e.backend;
    m.gameProfile = e.profile;
    m.configuration = "cold-load-no-persistent-save";
    m.mode = "extraction";
    m.warmup = warmup;
    m.repeat = repeat;
    m.allowSourceFallback = true;
    m.required = {true, false, false, false, false, false};
    m.comparisonStart = warmup + 1;
    m.comparisonReason = "Compare initialized gameplay observations; cold-load "
                         "boot is still executed and recorded";
    InputState start;
    start.start = true;
    InputState right;
    right.right = true;
    InputState jump = right;
    jump.primary = true;
    m.inputs = {{2, start, "Start/menu confirmation; gameplay access remains unverified"},
                {120, {}, "settle"},
                {120, right, "right input"},
                {2, jump, "primary input"},
                {118, right, "right input"}};
    m.checkpoints = {warmup + 122, m.frameCount()};
    m.notes = "Local commercial scenario; no independent semantic truth. Missing "
              "profiles remain partial. No retail data is published.";
    return Manifest::parse(m.serialize());
}
} // namespace mrr::compatibility
