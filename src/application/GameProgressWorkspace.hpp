// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/GameProgressFiles.hpp>
#include <array>
#include <functional>
#include <map>
#include <set>
namespace mrr {
class GameProgressWorkspace {
  public:
    enum class Operation {
        refresh,
        save,
        backup,
        attach,
        detach,
        exportFiles,
        importFiles,
        importRaw,
        restore,
        check
    };
    struct Request {
        Operation operation = Operation::refresh;
        std::optional<ProgressDevice> device;
        std::filesystem::path path;
        std::string profile = "default", backup, card = "card-1.mcd";
        bool create{}, confirmed{};
    };
    bool visible{};
    std::function<void()> mediaChanged;
    void bind(ICartridgeBackend *, std::filesystem::path privateRoot = {}, std::string_view backend = {});
    void inspectGame(std::filesystem::path privateRoot, std::string backend, std::string system,
                     std::string sha256);
    void request(Request);
    void update(); // Owning thread between renderer calls. Never from a widget.
    void draw();
    const std::vector<ProgressDevice> &devices() const noexcept { return devices_; }
    const std::string &status() const noexcept { return status_; }
    double lastOperationMilliseconds() const noexcept { return milliseconds_; }
    bool pending() const noexcept { return pending_.has_value(); }
    bool mounted(const ProgressDevice &) const;

  private:
    void refresh();
    ICartridgeBackend *core_{};
    std::filesystem::path privateRoot_;
    std::string backend_, system_, sha_, status_;
    ProgressMediaCapabilities capabilities_;
    std::vector<ProgressDevice> devices_;
    std::set<std::filesystem::path> active_;
    std::map<std::filesystem::path, ProgressStorageCheck> storage_;
    std::optional<Request> pending_;
    unsigned selected_{}, cardPort_ = 1;
    std::array<char, 65> profile_{'d', 'e', 'f', 'a', 'u', 'l', 't'};
    std::array<char, 1024> path_{};
    std::array<char, 240> backup_{};
    bool finishedSaving_{}, replaceConfirmed_{}, rawConfirmed_{};
    double milliseconds_{};
};
} // namespace mrr
