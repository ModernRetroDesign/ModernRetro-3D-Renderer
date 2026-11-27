#pragma once

#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <memory>

namespace mrr {
enum class CartridgeFormat : unsigned { gameBoy = 1, ines = 2, masterSystem = 4, megaDrive = 8, snes = 16, gba = 32, n64 = 64, psxExecutable = 128 };
constexpr CartridgeFormat operator|(CartridgeFormat a, CartridgeFormat b) {
    return static_cast<CartridgeFormat>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
constexpr bool accepts(CartridgeFormat formats, CartridgeFormat format) {
    return (static_cast<unsigned>(formats) & static_cast<unsigned>(format)) != 0;
}
EmulatorResult<CartridgeFormat> classifyCartridge(std::span<const std::uint8_t> header, std::uint64_t imageSize,
    std::optional<CartridgeFormat> preferred = std::nullopt);
struct CartridgeBackend {
    std::string_view id, name, version;
    std::span<const std::string_view> systems;
    CartridgeFormat format;
    std::unique_ptr<ICartridgeBackend> (*create)();
};

// Descriptors outlive the session. The active core and all views have one owner thread.
class CartridgeSession {
public:
    explicit CartridgeSession(std::span<const CartridgeBackend> available) : available_(available) {}
    ~CartridgeSession();
    EmulatorResult<> load(const std::filesystem::path& path, std::string_view backend = {}, std::string_view system = {},
                          const std::filesystem::path& firmwareRoot = {},const std::filesystem::path& saveRoot = {},
                          const PeripheralConfiguration& peripherals = {});
    std::span<const CartridgeBackend> available() const noexcept { return available_; }
    const CartridgeBackend* descriptor() const noexcept { return descriptor_; }
    ICartridgeBackend* active() noexcept { return active_.get(); }
    const ICartridgeBackend* active() const noexcept { return active_.get(); }
    const std::string& loadDiagnostic()const noexcept{return loadFailure_;}
private:
    std::span<const CartridgeBackend> available_;
    const CartridgeBackend* descriptor_{};
    std::unique_ptr<ICartridgeBackend> active_;
    std::string loadFailure_;
};
} // namespace mrr
