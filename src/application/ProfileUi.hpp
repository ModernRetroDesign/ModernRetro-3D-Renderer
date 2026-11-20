#pragma once

#include <ModernRetro3dRenderer/ProfileRuntime.hpp>

namespace mrr {

class ProfileUi {
public:
    std::optional<std::string> selected;
    bool reload{}, deactivate{};
    void refresh(ProfileManager& manager);
    void poll(ProfileRuntime& runtime, double seconds);
    void selector(const ProfileRuntime& runtime, std::string_view backend, std::string_view content,
                  std::string_view sha256 = {});
    void inspector(ProfileRuntime& runtime, const FrameState& frame);
    void save(ProfileRuntime& runtime);
private:
    std::vector<ProfileEntry> entries_;
    std::string catalogError_, saveMessage_, lastActive_;
    bool open_{}, changed_{}, save_{}, applyCopy_{}, editInstance_{};
    double nextPoll_{};
    int source_{};
    bool useBackground_{};
    std::array<char, 65> newId_{};
    std::array<float, 3> background_{};
    InstanceAppearanceEdit edit_;
};
} // namespace mrr
