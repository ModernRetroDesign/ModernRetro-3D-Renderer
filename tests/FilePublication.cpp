// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <atomic>
#include <array>
#include <barrier>
#include <chrono>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
namespace fs = std::filesystem;
using mrr::files::publishNewFile;
namespace {
#ifdef _WIN32
struct NativeHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~NativeHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
#endif
struct Owned {
    fs::path root = fs::temp_directory_path() /
                    ("mrr-publication-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Owned() { REQUIRE(fs::create_directory(root)); }
    ~Owned() { /* Retain small owned fixtures for diagnosis; no broad deletion. */ }
};
void write(const fs::path &p, const std::string &s) {
    std::ofstream out(p, std::ios::binary);
    out << s;
    out.close();
    REQUIRE(bool(out));
}
std::string read(const fs::path &p) {
#ifdef _WIN32
    // A rename's DELETE handle may still be open when the final name becomes
    // visible. Observe it with compatible sharing; never retry or treat a failed
    // open as empty/partial data. Every successful read still compares all bytes.
    NativeHandle file{CreateFileW(p.c_str(), GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (file.value == INVALID_HANDLE_VALUE)
        throw fs::filesystem_error("visibility reader open failed", p,
                                   {int(GetLastError()), std::system_category()});
    std::array<char, 65536> buffer{};
    std::string bytes;
    for (;;) {
        DWORD count{};
        if (!ReadFile(file.value, buffer.data(), DWORD(buffer.size()), &count, nullptr))
            throw fs::filesystem_error("visibility reader I/O failed", p,
                                       {int(GetLastError()), std::system_category()});
        if (!count) return bytes;
        bytes.append(buffer.data(), count);
    }
#else
    errno = 0;
    std::ifstream in(p, std::ios::binary);
    const auto openError = errno;
    if (!in.is_open()) {
        throw fs::filesystem_error("visibility reader open failed", p,
                                   {openError, std::generic_category()});
    }
    std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad())
        throw fs::filesystem_error("visibility reader I/O failed", p,
                                   std::make_error_code(std::errc::io_error));
    return bytes;
#endif
}
} // namespace
TEST_CASE("publication consumes a closed stage without altering its contents") {
    Owned t;
    const auto src = t.root / "stage", dst = t.root / "final";
    const std::string data("complete\0binary\xff", 16);
    write(src, data);
    publishNewFile(src, dst);
    CHECK_FALSE(fs::exists(src));
    CHECK(read(dst) == data);
    CHECK(fs::hard_link_count(dst) == 1);
}
TEST_CASE("publication rejects an existing destination and leaves caller-owned stage") {
    Owned t;
    const auto src = t.root / "stage", dst = t.root / "final";
    write(src, "new");
    write(dst, "sentinel");
    try {
        publishNewFile(src, dst);
        FAIL("existing destination accepted");
    } catch (const mrr::files::PublicationError &e) {
        CHECK(e.code() == std::errc::file_exists);
        CHECK_FALSE(e.published());
    }
    CHECK(read(src) == "new");
    CHECK(read(dst) == "sentinel");
    CHECK(fs::remove(src)); // Caller cleanup does not touch final.
    CHECK(read(dst) == "sentinel");
}
TEST_CASE("two simultaneous writers have one complete winner") {
    Owned t;
    for (int n = 0; n < 32; ++n) {
        const auto a = t.root / "a", b = t.root / "b", dst = t.root / "final";
        const std::string first(65536, 'a'), second(65536, 'b');
        write(a, first);
        write(b, second);
        std::barrier gate(3);
        std::atomic_int won{}, rejected{}, unexpected{};
        auto writer = [&](const fs::path &src) {
            gate.arrive_and_wait();
            try { publishNewFile(src, dst); ++won; }
            catch (const mrr::files::PublicationError &e) {
                if (!e.published() && (e.code() == std::errc::file_exists
#ifdef _WIN32
                                      || e.code().value() == ERROR_ALREADY_EXISTS || e.code().value() == ERROR_FILE_EXISTS
#endif
                                      )) ++rejected;
                else ++unexpected;
            }
            catch (...) { ++unexpected; }
        };
        std::thread x(writer, a), y(writer, b);
        gate.arrive_and_wait();
        x.join(); y.join();
        CHECK(won == 1); CHECK(rejected == 1); CHECK(unexpected == 0);
        const auto content = read(dst);
        CHECK((content == first || content == second));
        CHECK(fs::exists(a) != fs::exists(b));
        fs::remove(a); fs::remove(b); fs::remove(dst);
    }
}
TEST_CASE("readers only observe a complete published file") {
    Owned t;
    const std::string payload(4 * 1024 * 1024, 'v');
    unsigned observed = 0;
    for (int n = 0; n < 12; ++n) {
        const auto src = t.root / "stage", dst = t.root / "final";
        write(src, payload);
        std::atomic_bool done{}, invalid{}, started{};
        std::atomic_uint reads{};
        std::ostringstream readerDiagnostics;
        std::thread reader([&] {
            started = true;
            do {
                if (fs::exists(dst)) {
                    try {
                        const auto bytes = read(dst);
                        if (bytes != payload) {
                            invalid = true;
                            readerDiagnostics << "successful open returned " << bytes.size()
                                              << " bytes; expected " << payload.size() << '\n';
                        }
                    } catch (const fs::filesystem_error &e) {
                        invalid = true;
                        readerDiagnostics << e.what() << " [" << e.code().category().name()
                                          << ':' << e.code().value() << "]\n";
                    }
                    ++reads;
                }
                std::this_thread::yield();
            } while (!done || reads == 0);
        });
        while (!started) std::this_thread::yield();
        publishNewFile(src, dst);
        done = true;
        reader.join();
        INFO(readerDiagnostics.str());
        CHECK_FALSE(invalid);
        CHECK(reads > 0);
        observed += reads;
        fs::remove(dst);
    }
    std::cout << "Complete 4-MiB visibility observations: " << observed << '\n';
}
TEST_CASE("invalid paths and special entries cannot be published") {
    Owned t;
    const auto src = t.root / "stage", dst = t.root / "final";
    write(src, "owned");
    CHECK_THROWS_AS(publishNewFile({}, dst), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(t.root / "missing", dst), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(t.root, dst), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(src, {}), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(src, t.root / "missing" / "final"), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(src, src / "final"), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(src, t.root / ".." / "escape"), mrr::files::PublicationError);
    CHECK_THROWS_AS(publishNewFile(src, src), mrr::files::PublicationError);
    CHECK(read(src) == "owned");
    CHECK_FALSE(fs::exists(dst));
}
TEST_CASE("hardlink aliases of source and destination remain rejected") {
    Owned t;
    const auto src = t.root / "stage", alias = t.root / "alias", dst = t.root / "final";
    write(src, "owned");
    fs::create_hard_link(src, alias); // Intentional negative fixture, not publication.
    CHECK_THROWS_AS(publishNewFile(src, dst), mrr::files::PublicationError);
    CHECK(read(src) == "owned"); CHECK(read(alias) == "owned");
    CHECK_FALSE(fs::exists(dst));
    fs::remove(alias);
    write(dst, "sentinel");
    fs::create_hard_link(dst, alias);
    CHECK_THROWS_AS(publishNewFile(src, dst), mrr::files::PublicationError);
    CHECK(read(dst) == "sentinel"); CHECK(read(alias) == "sentinel");
}
TEST_CASE("symlinks including dangling destinations and aliased parents are rejected") {
    Owned t;
    const auto src = t.root / "stage", link = t.root / "link", dst = t.root / "final";
    write(src, "owned");
    std::error_code ec;
    fs::create_symlink(src, link, ec);
    if (ec) {
        std::cout << "Symlink fixture UNAVAILABLE: " << ec.category().name() << ':' << ec.value() << ' ' << ec.message() << '\n';
        WARN_MESSAGE(false, "Host cannot create symlink fixture; no permissions changed");
        return;
    }
    CHECK_THROWS_AS(publishNewFile(link, dst), mrr::files::PublicationError);
    fs::remove(link);
    fs::create_symlink(t.root / "absent", link);
    CHECK_THROWS_AS(publishNewFile(src, link), mrr::files::PublicationError);
    CHECK(fs::is_symlink(link));
    fs::remove(link);
    fs::create_directory_symlink(t.root, link);
    CHECK_THROWS_AS(publishNewFile(src, link / "final"), mrr::files::PublicationError);
    CHECK_FALSE(fs::exists(dst));
}
#ifdef _WIN32
TEST_CASE("visibility reader accepts the DELETE handle used by Windows rename") {
    Owned t;
    const auto file = t.root / "complete";
    const std::string payload(65536, 'r');
    write(file, payload);
    NativeHandle renameHandle{CreateFileW(file.c_str(), DELETE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr)};
    REQUIRE(renameHandle.value != INVALID_HANDLE_VALUE);
    NativeHandle incompatible{CreateFileW(file.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr)};
    const auto error = GetLastError();
    CHECK(incompatible.value == INVALID_HANDLE_VALUE);
    CHECK(error == ERROR_SHARING_VIOLATION);
    CHECK(read(file) == payload);
}
TEST_CASE("denied rename reports its native error without partial publication") {
    Owned t;
    const auto src = t.root / "stage", dst = t.root / "final";
    write(src, "owned");
    const auto held = CreateFileW(src.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    REQUIRE(held != INVALID_HANDLE_VALUE);
    try {
        publishNewFile(src, dst);
        CloseHandle(held);
        FAIL("rename accepted a source held without delete sharing");
    } catch (const mrr::files::PublicationError &e) {
        CloseHandle(held);
        std::cout << "Denied rename: " << e.code().category().name() << ':' << e.code().value() << '\n';
        CHECK(e.code().category() == std::system_category());
        CHECK((e.code().value() == ERROR_SHARING_VIOLATION || e.code().value() == ERROR_ACCESS_DENIED));
        CHECK_FALSE(e.published());
    }
    CHECK_FALSE(fs::exists(dst)); CHECK(read(src) == "owned");
    // The test releases its own handle before a new operation; no error retry in production.
    publishNewFile(src, dst);
    CHECK(read(dst) == "owned"); CHECK_FALSE(fs::exists(src));
}
#endif
