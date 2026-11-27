// SPDX-License-Identifier: MIT
#include "ProjectIo.hpp"
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <fstream>
#include <regex>
#include <set>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace mrr::project {
void demand(bool yes, std::string_view why) {
    if (!yes)
        throw std::runtime_error("Remaster project: " + std::string(why));
}
void Operation::check(std::string_view phase, unsigned done, unsigned total) const {
    if (cancelled && cancelled())
        throw std::runtime_error("Remaster operation cancelled");
    if (progress)
        progress(phase, done, total);
    if (boundary)
        boundary(phase);
}
bool digest(std::string_view s) {
    return s.size() == 64 &&
           std::ranges::all_of(s, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}
void identifier(std::string_view s) {
    static const std::regex pattern("[a-z0-9][a-z0-9_-]{0,95}");
    demand(std::regex_match(s.begin(), s.end(), pattern),
           "invalid identifier");
}
void semanticVersion(std::string_view s) {
    static const std::regex pattern("(0|[1-9][0-9]{0,8})\\.(0|[1-9][0-9]{0,8})\\.(0|[1-9][0-9]{0,8})");
    demand(std::regex_match(s.begin(), s.end(), pattern),
           "version must be major.minor.patch");
}
std::string token() {
    static std::atomic_uint counter{};
    return std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
           std::to_string(++counter);
}
std::string safeRelative(std::string_view s) {
    demand(!s.empty() && s.size() <= 240 && s.front() != '/' && s.back() != '/', "invalid relative path");
    std::string part;
    auto check = [&] {
        demand(!part.empty() && part != "." && part != ".." && part.back() != '.' && part.back() != ' ',
               "unsafe path segment");
        auto base = part.substr(0, part.find('.'));
        for (auto &c : base)
            if (c >= 'A' && c <= 'Z')
                c = char(c - 'A' + 'a');
        static constexpr std::array<std::string_view,22> reserved{
            "con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7",
            "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
        demand(std::find(reserved.begin(),reserved.end(),std::string_view(base))==reserved.end(),
               "reserved path segment");
        part.clear();
    };
    for (char c : s) {
        if (c == '/')
            check();
        else {
            demand((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                       c == '-' || c == '.',
                   "paths use portable ASCII");
            part += c;
        }
    }
    check();
    return std::string(s);
}
static void safeEntry(const Path &p) {
    const auto status = std::filesystem::symlink_status(p);
    demand(!std::filesystem::is_symlink(status), "symbolic link rejected");
#ifdef _WIN32
    const auto a = GetFileAttributesW(p.c_str());
    demand(a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_REPARSE_POINT), "reparse point rejected");
#endif
    if (std::filesystem::is_regular_file(status))
        demand(std::filesystem::hard_link_count(p) == 1, "hard link rejected");
    demand(!std::filesystem::exists(status) || std::filesystem::is_directory(status) ||
               std::filesystem::is_regular_file(status),
           "special file rejected");
}
void safeRoot(const Path &input) {
    const auto absolute = std::filesystem::absolute(input).lexically_normal();
    Path at = absolute.root_path();
    for (const auto &part : absolute.relative_path()) {
        at /= part;
        safeEntry(at);
    }
    demand(std::filesystem::is_directory(absolute), "root must be an existing directory");
}
Path confined(const Path &root, std::string_view relative, bool parents) {
    safeRoot(root);
    const Path rel(safeRelative(relative));
    auto at = std::filesystem::canonical(root);
    for (auto it = rel.begin(); it != rel.end(); ++it) {
        at /= *it;
        safeEntry(at);
        auto next = it;
        ++next;
        if (next != rel.end()) {
            if (parents && !std::filesystem::exists(at))
                demand(std::filesystem::create_directory(at), "cannot create owned parent");
            demand(std::filesystem::is_directory(at), "missing/non-directory parent");
        }
    }
    return at;
}
void durableFile(const Path &p) {
#ifdef _WIN32
    auto h = CreateFileW(p.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
    demand(h != INVALID_HANDLE_VALUE, "cannot flush file");
    const bool ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    demand(ok, "file flush failed");
#else
    const auto fd = ::open(p.c_str(), O_RDONLY);
    demand(fd >= 0, "cannot flush file");
    const auto rc = fsync(fd);
    ::close(fd);
    demand(rc == 0, "file flush failed");
    const auto parent = ::open(p.parent_path().c_str(), O_RDONLY | O_DIRECTORY);
    demand(parent >= 0, "cannot flush directory");
    const auto pc = fsync(parent);
    ::close(parent);
    demand(pc == 0, "directory flush failed");
#endif
}
std::string fileIdentity(const Path &p) {
    safeRoot(p.parent_path());
    safeEntry(p);
#ifdef _WIN32
    const auto h =
        CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    demand(h != INVALID_HANDLE_VALUE, "cannot read owned file identity");
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(h, &info) != 0;
    CloseHandle(h);
    demand(ok && !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && info.nNumberOfLinks == 1,
           "unsafe owned file identity");
    return std::to_string(info.dwVolumeSerialNumber) + ":" + std::to_string(info.nFileIndexHigh) + ":" +
           std::to_string(info.nFileIndexLow);
#else
    struct stat info{};
    demand(lstat(p.c_str(), &info) == 0 && S_ISREG(info.st_mode) && info.st_nlink == 1,
           "unsafe owned file identity");
    return std::to_string(info.st_dev) + ":" + std::to_string(info.st_ino);
#endif
}
void atomicJson(const Path &root, std::string_view rel, const Json &j) {
    const auto path = confined(root, rel, true);
    static_cast<void>(path);
    analysis::writeLocalJson(root, Path(rel), j.dump(), 500000);
    durableFile(path);
}
namespace {
class NewFile {
#ifdef _WIN32
    HANDLE file_ = INVALID_HANDLE_VALUE;
#else
    int file_ = -1;
#endif
  public:
    explicit NewFile(const Path &path) {
#ifdef _WIN32
        file_ = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        demand(file_ != INVALID_HANDLE_VALUE, "exclusive new file creation failed");
#else
        file_ = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
        demand(file_ >= 0, "exclusive new file creation failed");
#endif
    }
    ~NewFile() {
#ifdef _WIN32
        if (file_ != INVALID_HANDLE_VALUE)
            CloseHandle(file_);
#else
        if (file_ >= 0)
            ::close(file_);
#endif
    }
    void write(std::string_view bytes) {
        while (!bytes.empty()) {
#ifdef _WIN32
            DWORD written{};
            demand(WriteFile(file_, bytes.data(), DWORD(std::min<std::size_t>(bytes.size(), 65536)), &written,
                             nullptr) &&
                       written > 0,
                   "new file write failed");
#else
            const auto written = ::write(file_, bytes.data(), std::min<std::size_t>(bytes.size(), 65536));
            demand(written > 0, "new file write failed");
#endif
            bytes.remove_prefix(std::size_t(written));
        }
    }
    void flush() {
#ifdef _WIN32
        demand(FlushFileBuffers(file_) != 0, "new file flush failed");
#else
        demand(::fsync(file_) == 0, "new file flush failed");
#endif
    }
};
} // namespace
void publishNewFile(const Path &from, const Path &to) {
    safeRoot(from.parent_path());
    safeRoot(to.parent_path());
    safeEntry(from);
    safeEntry(to);
    files::publishNewFile(from, to);
#ifndef _WIN32
    durableFile(to);
#endif
}
void writeNew(const Path &p, std::string_view bytes) {
    safeRoot(p.parent_path());
    safeEntry(p);
    NewFile out(p);
    out.write(bytes);
    out.flush();
}
void copyNew(const Path &from, const Path &to, std::uint64_t maximum, const Operation &op) {
    safeRoot(from.parent_path());
    safeEntry(from);
    safeRoot(to.parent_path());
    safeEntry(to);
    demand(std::filesystem::is_regular_file(from), "invalid copy source");
    const auto size = std::filesystem::file_size(from);
    demand(size <= maximum, "file size budget exceeded");
    std::ifstream in(from, std::ios::binary);
    NewFile out(to);
    std::array<char, 65536> buf{};
    std::uint64_t n{};
    while (in) {
        op.check("asset-copy", unsigned(n / 65536), unsigned(size / 65536 + 1));
        in.read(buf.data(), buf.size());
        const auto got = in.gcount();
        n += std::uint64_t(got);
        demand(n <= maximum, "source grew during copy");
        out.write(std::string_view(buf.data(), std::size_t(got)));
    }
    demand(in.eof() && n == size, "copy failed or source changed");
    out.flush();
}
std::string readFile(const Path &p, std::uint64_t max) {
    safeRoot(p.parent_path());
    safeEntry(p);
    demand(std::filesystem::is_regular_file(p), "missing file");
    const auto n = std::filesystem::file_size(p);
    demand(n <= max, "file budget exceeded");
    std::string s(std::size_t(n), '\0');
    std::ifstream in(p, std::ios::binary);
    demand(bool(in.read(s.data(), std::streamsize(n))) && in.peek() == EOF, "read failed/source changed");
    return s;
}
void removeOwnedFile(const Path &root, std::string_view rel) {
    const auto p = confined(root, rel);
    if (std::filesystem::exists(p))
        demand(std::filesystem::is_regular_file(p) && std::filesystem::remove(p),
               "owned file removal failed");
}
Lease::Lease(const Path &p) {
    safeRoot(p.parent_path());
    safeEntry(p);
#ifdef _WIN32
    auto h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
    demand(h != INVALID_HANDLE_VALUE, "project/registry is already open for writing");
    handle_ = reinterpret_cast<std::intptr_t>(h);
#else
    const auto fd = ::open(p.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW, 0600);
    demand(fd >= 0, "cannot open lease");
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        ::close(fd);
        demand(false, "project/registry is already open for writing");
    }
    handle_ = fd;
#endif
}
Lease::~Lease() {
#ifdef _WIN32
    if (handle_ != -1)
        CloseHandle(reinterpret_cast<HANDLE>(handle_));
#else
    if (handle_ != -1)
        ::close(int(handle_));
#endif
}

// FIPS 180-4 SHA-256, streamed without a new runtime dependency.
namespace {
class Sha {
    std::array<std::uint32_t, 8> h{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<unsigned char, 64> block{};
    std::uint64_t size{};
    unsigned used{};
    void compress() {
        constexpr std::array<std::uint32_t, 64> k{
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        std::array<std::uint32_t, 64> w{};
        for (unsigned i = 0; i < 16; ++i)
            w[i] = (std::uint32_t(block[4 * i]) << 24) | (std::uint32_t(block[4 * i + 1]) << 16) |
                   (std::uint32_t(block[4 * i + 2]) << 8) | block[4 * i + 3];
        for (unsigned i = 16; i < 64; ++i) {
            auto a = w[i - 15], b = w[i - 2];
            w[i] = w[i - 16] + (std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3)) + w[i - 7] +
                   (std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10));
        }
        auto [a, b, c, d, e, f, g, q] = h;
        for (unsigned i = 0; i < 64; ++i) {
            auto t = q + (std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25)) + ((e & f) ^ (~e & g)) +
                     k[i] + w[i];
            auto u = (std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            q = g;
            g = f;
            f = e;
            e = d + t;
            d = c;
            c = b;
            b = a;
            a = t + u;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += q;
    }

  public:
    void add(std::string_view s) {
        size += s.size();
        for (unsigned char c : s) {
            block[used++] = c;
            if (used == 64) {
                compress();
                used = 0;
            }
        }
    }
    std::string finish() {
        auto bits = size * 8;
        block[used++] = 128;
        if (used > 56) {
            while (used < 64)
                block[used++] = 0;
            compress();
            used = 0;
        }
        while (used < 56)
            block[used++] = 0;
        for (int i = 7; i >= 0; --i)
            block[used++] = static_cast<unsigned char>(bits >> (8 * i));
        compress();
        std::string out;
        constexpr char hex[] = "0123456789abcdef";
        for (auto v : h)
            for (int i = 7; i >= 0; --i)
                out += hex[(v >> (4 * i)) & 15];
        return out;
    }
};
} // namespace
std::string sha256(std::string_view s) {
    Sha h;
    h.add(s);
    return h.finish();
}
std::string fileSha256(const Path &p, std::uint64_t maximum, const Operation &op) {
    safeRoot(p.parent_path());
    safeEntry(p);
    demand(std::filesystem::is_regular_file(p), "missing hash source");
    const auto n = std::filesystem::file_size(p);
    demand(n <= maximum, "hash size budget");
    Sha h;
    std::ifstream in(p, std::ios::binary);
    std::array<char, 65536> b{};
    std::uint64_t got{};
    while (in) {
        op.check("hash", unsigned(got / 65536), unsigned(n / 65536 + 1));
        in.read(b.data(), b.size());
        auto k = in.gcount();
        got += std::uint64_t(k);
        demand(got <= maximum, "hash source grew");
        h.add({b.data(), std::size_t(k)});
    }
    demand(in.eof() && got == n, "hash read failed");
    return h.finish();
}
} // namespace mrr::project
