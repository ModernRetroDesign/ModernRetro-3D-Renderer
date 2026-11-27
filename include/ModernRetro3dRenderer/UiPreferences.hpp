// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace mrr::ui {
enum class Theme { standard, highContrastDark, highContrastLight };
struct Preferences {
    unsigned version=1;
    float scale=1;
    Theme theme=Theme::standard;
    bool largeTargets{}, reducedMotion{}, setupComplete{}, localDiagnostics=true;
    bool gamepadMenu{}; // Explicit opt-in: Guide is then reserved for application UI, never Start.
    unsigned setupStep{};
    std::string locale="en", libraryDirectory, projectDirectory;
    bool operator==(const Preferences&) const = default;
};
void validate(const Preferences&);
std::string serialize(const Preferences&);
Preferences parsePreferences(std::string_view);
// Private app preferences only. Does not open or migrate a project/save/card.
class PreferenceStore {
public:
    explicit PreferenceStore(std::filesystem::path);
    ~PreferenceStore();
    PreferenceStore(const PreferenceStore&)=delete;
    PreferenceStore& operator=(const PreferenceStore&)=delete;
    Preferences load();
    void save(const Preferences&); // Existing project atomicJson + writer lease + stale-head check.
    const std::filesystem::path& root() const noexcept;
private:
    struct State;
    std::unique_ptr<State> state_;
};
struct Color { float r{},g{},b{}; };
struct ContrastPalette { Color background, surface, selected, text, disabled, focus; };
ContrastPalette palette(Theme);
float contrast(Color,Color);
float effectiveScale(float preference,float displayScale);
}
