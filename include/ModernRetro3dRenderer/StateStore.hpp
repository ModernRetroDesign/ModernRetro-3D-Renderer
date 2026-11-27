// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/SaveState.hpp>
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <deque>
#include <filesystem>
#include <memory>
#include <optional>
#include <thread>

namespace mrr::savestate {
struct Identity {
    std::string backend, version, revision, system, gameSha256, compatibility, configuration, coreBinarySha256;
    bool operator==(const Identity &) const = default;
};
struct Metadata {
    Identity identity;
    std::int64_t timestampUnixMs{};
    std::uint64_t frame{};
    std::string gameRevision, slotName, description, presentationProfile;
};
struct Packet { Metadata metadata; Image image; };
Result<std::vector<std::uint8_t>> encode(const Packet &);
Result<Packet> decode(std::span<const std::uint8_t>, const Identity &expected);
inline constexpr unsigned maxSlot=9; // zero is Quick; numbered slots 1..9.
struct SlotInfo { unsigned slot{};std::optional<Metadata> metadata;std::string warning;bool backup{}; };

// Host files only; never ROM/disc/battery paths. Holds a per-game writer lease.
class Store {
  public:
    Store(std::filesystem::path root, Identity, std::filesystem::path forbiddenSourceRoot = {});
    ~Store();
    Store(const Store&)=delete;
    Store& operator=(const Store&)=delete;
    Result<> write(unsigned slot, const Packet &);
    Result<Packet> read(unsigned slot) const;
    Result<std::vector<SlotInfo>> list() const;
    Result<> remove(unsigned slot);
    const std::filesystem::path &directory() const;
  private:
    struct State;
    std::unique_ptr<State> state_;
};

struct LoadOutcome {
    bool loaded{}, recovered{}, blocked{};
    std::uint64_t generation{};
    std::optional<Error> error;
};
// A native failed load is not assumed atomic. A genuine recovery image is saved
// before loading. A failed recovery blocks further scheduled execution.
class Transaction {
  public:
    explicit Transaction(ICartridgeBackend &backend):backend_(backend),owner_(std::this_thread::get_id()){}
    LoadOutcome load(const Image &);
    std::uint64_t generation() const {return generation_;}
    bool blocked() const {return blocked_;}
    void resetAfterNativeReset(){blocked_=false;++generation_;}
  private:
    ICartridgeBackend &backend_;
    std::thread::id owner_;
    std::uint64_t generation_{};
    bool blocked_{};
};

// Rewind foundation: opaque genuine snapshots, byte/count/age bounds, no delta
// serializer. Opt-in callers choose capture frequency after measuring cost.
class History {
  public:
    explicit History(std::size_t bytes=64*1024*1024,std::size_t count=60):limit_(bytes),count_(count){}
    bool push(Packet);
    std::optional<Packet> before(std::uint64_t frame);
    void clear(){items_.clear();bytes_=0;}
    std::size_t bytes() const{return bytes_;}
    std::size_t size() const{return items_.size();}
  private:
    std::deque<Packet> items_;
    std::size_t bytes_{},limit_{},count_{};
};
} // namespace mrr::savestate
