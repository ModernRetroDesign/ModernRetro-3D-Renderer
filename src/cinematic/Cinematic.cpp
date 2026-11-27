// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace mrr::cinematic {
namespace {
void demand(bool value, std::string_view why) {
    if (!value)
        throw std::runtime_error(std::string(why));
}
float lerp(float a, float b, float t) { return a + (b - a) * t; }
Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
std::optional<std::uint32_t> read(const IEmulatorBackend &core, const audio::ObservationSource &field) {
    if (field.region.empty() || (field.width != 1 && field.width != 2 && field.width != 4))
        return {};
    std::array<std::byte, 4> bytes{};
    if (!std::holds_alternative<std::monostate>(
            core.readMemory(field.region, field.offset, std::span(bytes).first(field.width))))
        return {};
    std::uint32_t out{};
    for (unsigned i = 0; i < field.width; ++i) {
        if (field.bigEndian)
            out = (out << 8) | std::to_integer<unsigned>(bytes[i]);
        else
            out |= std::uint32_t(std::to_integer<unsigned>(bytes[i])) << (8 * i);
    }
    return out;
}
double timestamp(std::string_view s) {
    static const std::regex pattern(R"((\d{2}):([0-5]\d):([0-5]\d),(\d{3}))");
    std::cmatch match;
    const std::string value(s);
    demand(std::regex_match(value.c_str(), match, pattern), "Subtitle timestamp must be HH:MM:SS,mmm");
    return std::stoi(match[1]) * 3600 + std::stoi(match[2]) * 60 + std::stoi(match[3]) +
           std::stoi(match[4]) / 1000.0;
}
bool validText(std::string_view s) {
    // Strict UTF-8: reject overlong encodings, surrogates, control bytes and out-of-range scalars.
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i++]);
        if (c < 0x80) {
            if (c < 32 && c != '\n' && c != '\r' && c != '\t')
                return false;
            continue;
        }
        unsigned count{}, value{}, minimum{};
        if (c >= 0xc2 && c <= 0xdf) {
            count = 1;
            value = c & 31;
            minimum = 0x80;
        } else if (c >= 0xe0 && c <= 0xef) {
            count = 2;
            value = c & 15;
            minimum = 0x800;
        } else if (c >= 0xf0 && c <= 0xf4) {
            count = 3;
            value = c & 7;
            minimum = 0x10000;
        } else
            return false;
        if (i + count > s.size())
            return false;
        for (unsigned j = 0; j < count; ++j) {
            const auto d = static_cast<unsigned char>(s[i++]);
            if ((d & 0xc0) != 0x80)
                return false;
            value = (value << 6) | (d & 63);
        }
        if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
            return false;
    }
    return true;
}
} // namespace
CameraSample sampleCamera(std::span<const CameraKey> keys, double seconds) {
    demand(!keys.empty() && std::isfinite(seconds), "Camera track unavailable");
    auto right = std::upper_bound(keys.begin(), keys.end(), seconds,
                                  [](double t, const auto &key) { return t < key.seconds; });
    if (right == keys.begin())
        return {right->camera, right->exposure};
    if (right == keys.end())
        return {keys.back().camera, keys.back().exposure};
    const auto &a = *(right - 1);
    const auto &b = *right;
    float t = static_cast<float>(std::clamp((seconds - a.seconds) / (b.seconds - a.seconds), 0.0, 1.0));
    if (b.ease == Ease::cut)
        t = 0;
    else if (b.ease == Ease::smooth)
        t = t * t * (3 - 2 * t);
    CameraState camera = a.camera;
    camera.eye = lerp(a.camera.eye, b.camera.eye, t);
    camera.target = lerp(a.camera.target, b.camera.target, t);
    camera.up = normalized(lerp(a.camera.up, b.camera.up, t), a.camera.up);
    camera.verticalFov = lerp(a.camera.verticalFov, b.camera.verticalFov, t);
    camera.orthoHeight = lerp(a.camera.orthoHeight, b.camera.orthoHeight, t);
    camera.nearPlane = lerp(a.camera.nearPlane, b.camera.nearPlane, t);
    camera.farPlane = lerp(a.camera.farPlane, b.camera.farPlane, t);
    // A crossing look-at target must not create a singular view matrix.
    if (dot(camera.target - camera.eye, camera.target - camera.eye) < 1e-8F)
        camera.target = camera.eye + normalized(a.camera.target - a.camera.eye, {0, 0, -1});
    const auto basis = cross(camera.target - camera.eye, camera.up);
    if (dot(basis, basis) < 1e-8F)
        camera.up = cameraBasis(a.camera).up;
    return {camera, lerp(a.exposure, b.exposure, t)};
}
std::vector<Cue> parseSubRip(std::string_view text) {
    demand(text.size() <= 1024 * 1024 && validText(text),
           "Subtitle file exceeds bounds or contains invalid UTF-8");
    std::string normalizedText(text);
    for (std::size_t i = 0; i < normalizedText.size(); ++i)
        if (normalizedText[i] == '\r')
            demand(i + 1 < normalizedText.size() && normalizedText[i + 1] == '\n', "Lone CR in SRT file");
    normalizedText.erase(std::remove(normalizedText.begin(), normalizedText.end(), '\r'),
                         normalizedText.end());
    if (normalizedText.starts_with("\xef\xbb\xbf"))
        normalizedText.erase(0, 3);
    std::istringstream input(normalizedText);
    std::string line;
    std::vector<Cue> result;
    unsigned expected = 1;
    while (std::getline(input, line)) {
        if (line.empty())
            continue;
        demand(line == std::to_string(expected++), "SRT cues require consecutive indices starting at one");
        demand(bool(std::getline(input, line)), "Missing SRT timing");
        const auto arrow = line.find(" --> ");
        demand(arrow != std::string::npos && line.size() == 29, "Invalid SRT timing line");
        Cue cue;
        cue.begin = timestamp(std::string_view(line).substr(0, arrow));
        cue.end = timestamp(std::string_view(line).substr(arrow + 5));
        demand(cue.begin < cue.end && cue.end <= 7200, "Invalid SRT cue range");
        while (std::getline(input, line) && !line.empty()) {
            if (!cue.text.empty())
                cue.text += '\n';
            cue.text += line;
        }
        demand(!cue.text.empty() && cue.text.size() <= 4096 &&
                   cue.text.find_first_of("<>") == std::string::npos,
               "Empty, oversized or markup SRT cue");
        demand(result.empty() || cue.begin >= result.back().end, "Overlapping or unordered SRT cues");
        result.push_back(std::move(cue));
        demand(result.size() <= 1024, "Too many SRT cues");
    }
    demand(!result.empty(), "Empty subtitle track");
    return result;
}
AspectLayout videoLayout(unsigned w, unsigned h, float sar, Viewport dest, Aspect policy, Rect2D crop) {
    demand(w && h && std::isfinite(sar) && sar > 0 && sar <= 16 && dest.width > 0 && dest.height > 0,
           "Invalid cinematic viewport");
    AspectLayout out{
        {dest.x, dest.y, dest.width, dest.height}, {dest.x, dest.y, dest.width, dest.height}, {0, 0, 1, 1}};
    if (policy == Aspect::reframe) {
        demand(crop.x >= 0 && crop.y >= 0 && crop.width > 0 && crop.height > 0 && crop.x + crop.width <= 1 &&
                   crop.y + crop.height <= 1,
               "Invalid authored reframe");
        out.uv = {crop.x, crop.y, crop.x + crop.width, crop.y + crop.height};
    }
    if (policy == Aspect::stretch)
        return out;
    const float source = float(w) * sar * (out.uv.u1 - out.uv.u0) / (float(h) * (out.uv.v1 - out.uv.v0));
    const float target = dest.width / dest.height;
    if (policy == Aspect::fill) {
        if (source > target) {
            const float range = target / source;
            out.uv.u0 = (1 - range) * .5F;
            out.uv.u1 = 1 - out.uv.u0;
        } else {
            const float range = source / target;
            out.uv.v0 = (1 - range) * .5F;
            out.uv.v1 = 1 - out.uv.v0;
        }
    } else if (source > target) {
        out.bounds.height = dest.width / source;
        out.bounds.y += (dest.height - out.bounds.height) * .5F;
    } else {
        out.bounds.width = dest.height * source;
        out.bounds.x += (dest.width - out.bounds.width) * .5F;
    }
    return out;
}
Observation observe(const IEmulatorBackend &core, const Detection &detection, std::uint64_t generation) {
    Observation out;
    out.generation = generation;
    const auto frame = core.frameNumber();
    if (const auto *number = std::get_if<std::uint64_t>(&frame))
        out.frame = *number;
    else
        return out;
    if (!detection.guard.empty()) {
        if (detection.guard.size() > 64) {
            out.diagnostic = "Invalid cinematic source guard";
            return out;
        }
        std::array<std::byte, 64> bytes{};
        if (!std::holds_alternative<std::monostate>(
                core.readMemory(detection.guardRegion, detection.guardOffset,
                                std::span(bytes).first(detection.guard.size()))) ||
            !std::equal(detection.guard.begin(), detection.guard.end(), bytes.begin())) {
            out.diagnostic = "Waiting for verified cinematic source guard";
            return out;
        }
    }
    out.identity = read(core, detection.identity);
    out.available = out.identity.has_value();
    out.verified =
        detection.identity.verified && (detection.active.region.empty() || detection.active.verified);
    out.skipVerified = detection.skip.verified;
    out.positionVerified = detection.position.verified;
    out.dialogueVerified = detection.dialogue.verified;
    out.sceneVerified = detection.scene.verified;
    out.evidence = detection.identity.evidence;
    out.active = out.identity && *out.identity != 0;
    if (!detection.active.region.empty()) {
        const auto active = read(core, detection.active);
        out.available &= active.has_value();
        out.active = active && *active == detection.activeValue;
    }
    out.position = read(core, detection.position);
    out.skip = read(core, detection.skip);
    out.scene = read(core, detection.scene);
    out.dialogue = read(core, detection.dialogue);
    if (!out.available)
        out.diagnostic = "Cinematic identity unavailable or unverified; original retained";
    return out;
}
void Controller::activate(std::shared_ptr<const Profile> profile, const audio::Binding &binding) {
    demand(profile && profile->binding == binding, "Cinematic binding mismatch; previous profile retained");
    // A profile edit may preserve an already observed native start only when the
    // exact content, read contract and sequence source conditions are unchanged.
    // This carries no native state and never infers a missing start after restore.
    const Sequence *next{};
    if (profile_ && profile_->binding == profile->binding && profile_->detection == profile->detection &&
        state_.active && state_.sequence && state_.sequence->verified && anchored_ &&
        state_.sequence->sync == Sync::emulatedFrames) {
        for (const auto &sequence : profile->sequences)
            if (sequence.verified && sequence.sync == Sync::emulatedFrames &&
                sequence.sourceId == state_.sequence->sourceId && sequence.scene == state_.sequence->scene &&
                (!next || sequence.priority > next->priority))
                next = &sequence;
    }
    const auto prior = state_;
    const auto start = startFrame_;
    const auto wasAnchored = anchored_;
    const auto previousFrame = previousFrame_;
    const auto previousSkip = previousSkip_;
    const auto previousPosition = previousPosition_;
    const auto previousIdentity = previousIdentity_;
    discontinuity();
    profile_ = std::move(profile);
    mode_ = profile_->mode;
    if (next) {
        const auto epoch = state_.epoch;
        state_ = prior;
        state_.epoch = epoch;
        state_.sequence = next;
        state_.event = Event::changed;
        state_.eventId = ++events_;
        startFrame_ = start;
        anchored_ = wasAnchored;
        previousFrame_ = previousFrame;
        previousSkip_ = previousSkip;
        previousPosition_ = previousPosition;
        previousIdentity_ = previousIdentity;
        if (mode_ == Mode::original) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Original cinematic mode";
        }
    }
}
void Controller::clear() {
    discontinuity();
    profile_.reset();
    mode_ = Mode::original;
    requireAuthoredStart_=false;
}
void Controller::discontinuity() {
    const auto epoch = state_.epoch + 1;
    state_ = {};
    state_.epoch = epoch;
    previousFrame_.reset();
    previousSkip_.reset();
    suppressedId_.reset();
    previousPosition_.reset();
    previousIdentity_.reset();
    seenInactive_ = anchored_ = false;
    authoredSeconds_ = 0;
}
const State &Controller::advance(Observation observation, unsigned numerator, unsigned denominator,
                                 bool paused, bool fast, double wall) {
    const bool restore =
        previousFrame_ &&
        (observation.generation != generation_ || observation.frame < *previousFrame_ ||
         (observation.positionVerified && previousPosition_ && observation.position &&
          previousIdentity_ == observation.identity && *observation.position < *previousPosition_));
    if (restore)
        discontinuity();
    const bool sameFrame = previousFrame_ && *previousFrame_ == observation.frame;
    const bool skipped =
        observation.skipVerified && previousSkip_ && observation.skip && *previousSkip_ != *observation.skip;
    previousSkip_ = observation.skipVerified ? observation.skip : std::nullopt;
    previousFrame_ = observation.frame;
    generation_ = observation.generation;
    previousPosition_ = observation.position;
    previousIdentity_ = observation.identity;
    const auto *old = state_.sequence;
    state_.original = observation;
    state_.event = Event::none;
    const Sequence *chosen{};
    if (profile_ && observation.available && observation.verified && observation.active)
        for (const auto &sequence : profile_->sequences)
            if (sequence.verified && observation.identity && sequence.sourceId == *observation.identity &&
                (!sequence.scene || (observation.sceneVerified && sequence.scene == observation.scene)) &&
                (!chosen || sequence.priority > chosen->priority))
                chosen = &sequence;
    if (observation.available && observation.verified &&
        (!observation.active || observation.identity != suppressedId_))
        suppressedId_.reset();
    if (skipped)
        suppressedId_ = observation.identity;
    if (skipped || (suppressedId_ && observation.identity == suppressedId_))
        chosen = nullptr;
    if (observation.available && observation.verified && !observation.active) {
        seenInactive_ = true;
        requireAuthoredStart_=false;
    }
    if (!chosen) {
        state_.active = false;
        state_.sequence = nullptr;
        state_.seconds = 0;
        state_.playback = old ? Playback::ended : Playback::idle;
        state_.event = skipped ? Event::skipped : old ? Event::ended : Event::none;
        state_.diagnostic = observation.diagnostic.empty() ? "Original cinematic/gameplay presentation"
                                                           : observation.diagnostic;
    } else {
        state_.active = true;
        state_.sequence = chosen;
        if (old != chosen || restore) {
            anchored_ = seenInactive_ || old != nullptr;
            seenInactive_ = false;
            startFrame_ = observation.frame;
            startWall_ = wall;
            previousWall_ = wall;
            authoredSeconds_ = 0;
            state_.event = restore ? Event::restored : old ? Event::changed : Event::started;
        } else if (!sameFrame)
            state_.event = paused ? Event::paused : Event::progressing;
        state_.approximate = chosen->sync == Sync::authored;
        bool usable = numerator && denominator;
        double seconds{};
        if (chosen->sync == Sync::source) {
            usable = observation.position.has_value() && profile_->detection.position.verified;
            seconds = observation.position ? *observation.position / profile_->detection.ticksPerSecond : 0;
        } else if (chosen->sync == Sync::emulatedFrames) {
            usable &= anchored_;
            seconds = usable ? double(observation.frame - startFrame_) * denominator / numerator : 0;
        } else {
            usable &= !requireAuthoredStart_;
            if (!paused && !fast && std::isfinite(wall) && wall >= previousWall_)
                authoredSeconds_ += std::min(wall - previousWall_, .25);
            previousWall_ = wall;
            seconds = authoredSeconds_;
        }
        state_.seconds = std::max(0.0, seconds * chosen->speed + chosen->offset);
        if (mode_ == Mode::original) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Original cinematic mode";
        } else if (!std::isfinite(state_.seconds) || state_.seconds > 7200) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Cinematic timeline exceeds the supported two-hour budget; original retained";
        } else if (chosen->type == Type::unknown) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Cinematic type unqualified; original retained";
        } else if (fast) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Fast-forward/rewind: original output; replacement suspended";
        } else if (!usable) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Required source timeline unavailable; original retained";
        } else if (chosen->requireDialogue && (!observation.dialogue || !observation.dialogueVerified)) {
            state_.playback = Playback::fallback;
            state_.diagnostic = "Required semantic dialogue unavailable; whole original retained";
        } else {
            state_.playback = paused ? Playback::paused : Playback::playing;
            state_.diagnostic = state_.approximate
                                    ? "Authored presentation clock: approximate synchronization"
                                    : "Verified cinematic mapping follows emulator-owned timeline";
        }
    }
    if (state_.event != Event::none)
        state_.eventId = ++events_;
    return state_;
}
std::vector<const Cue *> Controller::cues() const {
    std::vector<const Cue *> result;
    if (!state_.active || !state_.sequence || !profile_)
        return result;
    const double time = state_.seconds + state_.sequence->subtitleOffset;
    for (const auto &cue : state_.sequence->cues)
        if (time >= cue.begin && time < cue.end && (cue.locale.empty() || cue.locale == profile_->locale) &&
            (!cue.dialogue || (state_.original.dialogueVerified && cue.dialogue == state_.original.dialogue)))
            result.push_back(&cue);
    return result;
}
} // namespace mrr::cinematic
