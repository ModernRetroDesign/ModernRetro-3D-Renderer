// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <functional>
namespace mrr {
class DiscWorkspace {
  public:
    enum class Operation { eject, insert, cancel };
    struct Request {
        Operation operation{};
        unsigned disc{};
        bool confirmed{};
    };
    bool visible{};
    std::function<void()> mediaChanged, openLibrary;
    void bind(ICartridgeBackend *);
    void request(Request);
    void update();
    void draw();
    const media::DiscStatus &status() const noexcept { return status_; }
    const std::string &message() const noexcept { return message_; }

  private:
    ICartridgeBackend *core_{};
    media::DiscStatus status_;
    std::optional<Request> pending_;
    unsigned selected_{};
    bool confirmed_{};
    std::string message_;
};
} // namespace mrr
