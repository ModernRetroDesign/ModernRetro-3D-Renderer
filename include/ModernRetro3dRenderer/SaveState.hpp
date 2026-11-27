// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace mrr::savestate {
inline constexpr std::size_t maxPayloadBytes = 128 * 1024 * 1024;
inline constexpr std::size_t maxAdapterBytes = 16 * 1024 * 1024;
enum class ErrorCode { unsupported, wrongState, wrongThread, invalid, incompatible, io, busy, nativeFailure, recoveryFailure };
struct Error {
    ErrorCode code{};
    std::string message;
    bool stateMayHaveChanged{};
};
template<class T = std::monostate> using Result = std::variant<T, Error>;
enum class Status { supportedVerified, supportedWithRestrictions, saveFailed, loadFailed,
    continuationFailed, presentationFailed, upstreamEmulatorLimitation, adapterIntegrationFailure, notYetVerified };
inline constexpr const char* statusName(Status status) {
    switch(status){
    case Status::supportedVerified:return "SUPPORTED_VERIFIED";
    case Status::supportedWithRestrictions:return "SUPPORTED_WITH_RESTRICTIONS";
    case Status::saveFailed:return "SAVE_FAILED";
    case Status::loadFailed:return "LOAD_FAILED";
    case Status::continuationFailed:return "CONTINUATION_FAILED";
    case Status::presentationFailed:return "PRESENTATION_FAILED";
    case Status::upstreamEmulatorLimitation:return "UPSTREAM_EMULATOR_LIMITATION";
    case Status::adapterIntegrationFailure:return "ADAPTER_INTEGRATION_FAILURE";
    default:return "NOT_YET_VERIFIED";
    }
}
struct Capabilities {
    bool save{}, load{};
    std::string compatibility;
    std::string reason;
    Status status=Status::notYetVerified;
};
// Native payload is opaque and unchanged. Adapter bytes contain only publication
// caches/bookkeeping, never reconstructed CPU/device state or Vulkan handles.
struct Image {
    std::vector<std::uint8_t> payload;
    std::vector<std::uint8_t> adapter;
    std::uint64_t frame{};
    std::string payloadSha256, adapterSha256;
    // Transient PCM emitted by an upstream synchronized save. Not serialized,
    // retained in history, or replayed when loading a state.
    std::vector<float> boundaryAudio;
};
} // namespace mrr::savestate

namespace mrr {
// All calls, including capability queries, belong to the backend owner thread,
// between stepFrame calls. No renderer/audio/asset-worker callback may invoke it.
class IEmulatorSaveState {
  public:
    virtual ~IEmulatorSaveState() = default;
    virtual savestate::Capabilities stateCapabilities() const = 0;
    virtual savestate::Result<savestate::Image> saveState() = 0;
    virtual savestate::Result<> loadState(const savestate::Image &) = 0;
};
} // namespace mrr
