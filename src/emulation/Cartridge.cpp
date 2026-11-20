#include <ModernRetro3dRenderer/CartridgeBackend.hpp>

#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <limits>

namespace mrr {
std::optional<std::string> cartridgeSha256(std::span<const std::uint8_t> bytes) {
    if (bytes.size() > std::numeric_limits<ULONG>::max()) { return {}; }
    std::array<unsigned char, 32> hash{};
    BCRYPT_ALG_HANDLE algorithm{};
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) { return {}; }
    const auto status = BCryptHash(algorithm, nullptr, 0, const_cast<unsigned char*>(bytes.data()),
        static_cast<ULONG>(bytes.size()), hash.data(), static_cast<ULONG>(hash.size()));
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status < 0) { return {}; }
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    result.reserve(hash.size() * 2);
    for (const auto value : hash) { result += digits[value >> 4]; result += digits[value & 15]; }
    return result;
}

std::optional<std::size_t> gameBoyDeclaredRomSize(std::span<const std::uint8_t> header) noexcept {
    if (header.size() < 0x150) { return {}; }
    std::uint8_t checksum{};
    for (std::size_t i = 0x134; i < 0x14d; ++i) { checksum = static_cast<std::uint8_t>(checksum - header[i] - 1); }
    if (checksum != header[0x14d] || header[0x149] > 5) { return {}; }
    const auto size = header[0x148];
    if (size <= 8) { return std::size_t{32 * 1024} << size; }
    if (size >= 0x52 && size <= 0x54) { return std::array<std::size_t, 3>{72, 80, 96}[size - 0x52] * (16 * 1024); }
    return {};
}

std::string_view emulatorErrorName(EmulatorError error) noexcept {
    switch (error) {
    case EmulatorError::unsupported: return "unsupported cartridge, region, or operation";
    case EmulatorError::wrongState: return "wrong lifecycle state";
    case EmulatorError::unknownGame: return "unknown cartridge format";
    case EmulatorError::invalidAddress: return "invalid memory range";
    case EmulatorError::unreadableFile: return "cannot read the ROM file";
    case EmulatorError::invalidContent: return "invalid cartridge size or header";
    case EmulatorError::backendFailure: return "emulator or hash initialization failed";
    case EmulatorError::ambiguousContent: return "ambiguous cartridge header. Select an emulator or system";
    }
    return "unknown emulator error";
}
} // namespace mrr
