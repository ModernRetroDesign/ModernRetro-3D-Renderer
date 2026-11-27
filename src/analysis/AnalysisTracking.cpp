#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <stdexcept>
#include <tuple>

namespace mrr::analysis {
namespace {
void require(bool condition, std::string_view message) {
    if (!condition)
        throw std::runtime_error(std::string(message));
}
double distance(Vec3 a, Vec3 b) {
    const auto v = a - b;
    return std::sqrt(dot(v, v));
}
double direction(Action action, Meaning meaning) {
    if (meaning == Meaning::horizontal)
        return action == Action::right ? 1 : action == Action::left ? -1 : 0;
    if (meaning == Meaning::vertical)
        return action == Action::jump ? 1 : action == Action::fall ? -1 : 0;
    if (meaning == Meaning::depth)
        return action == Action::forward ? 1 : action == Action::backward ? -1 : 0;
    if (meaning == Meaning::health)
        return action == Action::heal ? 1 : action == Action::damage ? -1 : 0;
    return 0;
}
std::uint64_t signature(std::span<const std::int64_t> values) {
    return contentDigest(std::as_bytes(values));
}
std::optional<std::uint64_t> integer(const Value &value) {
    if (const auto *v = std::get_if<std::uint64_t>(&value))
        return *v;
    if (const auto *v = std::get_if<std::int64_t>(&value); v && *v >= 0)
        return std::uint64_t(*v);
    return {};
}
} // namespace
std::string_view actionName(Action action) {
    static constexpr std::array names{"Still", "Move left", "Move right",   "Forward", "Backward",    "Jump",
                                      "Fall",  "Land",      "Wall contact", "Turn",    "Camera only", "Damage",
                                      "Heal",  "Attack",    "Fire",         "Spawn",   "Disappear",   "Level change",
                                      "Menu",  "Pause",     "Custom"};
    return names.at(static_cast<unsigned>(action));
}
void Experiment::append(Observation observation) {
    require(observation.snapshot && limits_.history && limits_.history <= 256 &&
                limits_.historyBytes <= 256 * 1024 * 1024,
            "Invalid observation/history limit");
    require(observation.snapshot->byteSize() <= limits_.historyBytes && observation.label.size() <= 512 &&
                observation.graphics.size() <= 4096,
            "Observation exceeds resource limits");
    if (!observations_.empty())
        require(observation.snapshot->context == observations_.back().snapshot->context &&
                    observation.snapshot->frame > observations_.back().snapshot->frame,
                "Observation context/frame changed; start a new experiment");
    for (const auto &g : observation.graphics)
        require(g.identity.size() <= 256 && g.source.size() <= 256, "Graphics identifier exceeds limit");
    if (observation.decoded) {
        require(observation.decoded->objects.size() <= 256 && observation.decoded->events.size() <= 256,
                "Decoded metadata exceeds limit");
        // Record semantic metadata/references, not extracted images or GPU buffers.
        observation.decoded->geometry.reset();
        observation.decoded->graphics.reset();
        observation.decoded->world.reset();
    }
    bytes_ += observation.snapshot->byteSize();
    observations_.push_back(std::move(observation));
    while (observations_.size() > limits_.history || bytes_ > limits_.historyBytes) {
        bytes_ -= observations_.front().snapshot->byteSize();
        observations_.pop_front();
        ++evictions_;
    }
}
std::vector<Candidate> rank(const MemorySearch &search, const Experiment &experiment, Meaning meaning,
                            const RankWeights &weights, unsigned maximum) {
    require(!search.running() && maximum > 0 && maximum <= 4096, "Ranking requires completed scan and bounded results");
    for (auto w :
         {weights.direction, weights.still, weights.reverse, weights.smoothness, weights.repetition, weights.graphics})
        require(std::isfinite(w) && w >= 0 && w <= 100, "Invalid ranking weights");
    std::vector<Candidate> ranked;
    const auto &observations = experiment.observations();
    struct ReferenceSamples {
        std::string identity;
        CoordinateSpace space;
        std::map<const Observation *, Vec3> values;
    };
    std::vector<ReferenceSamples> paths;
    std::map<std::string, unsigned> pathIndex;
    if (!observations.empty())
        for (const auto &g : observations.front().graphics) {
            if (paths.size() >= 64)
                break;
            if (pathIndex.emplace(g.identity, unsigned(paths.size())).second)
                paths.push_back({g.identity, g.space, {}});
        }
    for (const auto &observation : observations)
        for (const auto &g : observation.graphics) {
            const auto index = pathIndex.find(g.identity);
            if (index != pathIndex.end() && paths[index->second].space == g.space)
                paths[index->second].values.emplace(&observation, g.position);
        }
    const auto count = std::min<std::size_t>(search.count(), maximum);
    for (std::size_t index = 0; index < count; ++index) {
        auto candidate = search.candidate(index);
        candidate.history.clear();
        std::vector<double> values;
        std::vector<const Observation *> usable;
        for (const auto &observation : observations) {
            if (observation.snapshot->context != candidate.context)
                continue;
            try {
                const auto &regions = observation.snapshot->regions;
                const auto r = std::ranges::find_if(
                    regions, [&](const auto &image) { return image.identity == candidate.region; });
                if (r == regions.end())
                    continue;
                const auto value =
                    interpret(observation.snapshot->view(candidate.region.id, candidate.offset,
                                                         candidate.encoding.width, candidate.region.bank),
                              candidate.encoding);
                if (value)
                    if (const auto numeric = number(*value)) {
                        candidate.history.push_back({observation.snapshot->frame, *value});
                        values.push_back(*numeric);
                        usable.push_back(&observation);
                    }
            } catch (const std::exception &) {
            }
        }
        if (values.size() < 2) {
            candidate.contradictions.push_back("Insufficient comparable numeric observations");
            ranked.push_back(std::move(candidate));
            continue;
        }
        unsigned still{}, stable{}, positive{}, negative{}, agree{}, oppose{}, events{}, eventChanges{},
            cameraChanges{}, moving{}, repeated{};
        double acceleration{}, magnitude{}, previousDelta{};
        std::map<Action, std::pair<unsigned, unsigned>> repetitions;
        for (unsigned i = 1; i < values.size(); ++i) {
            const auto delta = values[i] - values[i - 1];
            const bool changed = std::abs(delta) > 1e-7;
            const auto action = usable[i]->action;
            const auto expected = direction(action, meaning);
            if (action == Action::still || action == Action::wall || action == Action::pause) {
                ++still;
                if (!changed)
                    ++stable;
            }
            if (expected) {
                if (expected > 0)
                    ++positive;
                else
                    ++negative;
                if (delta * expected > 0)
                    ++agree;
                else if (delta * expected < 0)
                    ++oppose;
            }
            if (action == Action::camera && changed)
                ++cameraChanges;
            if (action != Action::still && action != Action::pause && action != Action::camera) {
                ++events;
                if (changed)
                    ++eventChanges;
            }
            if (changed) {
                ++moving;
                magnitude += std::abs(delta);
            }
            acceleration += std::abs(delta - previousDelta);
            previousDelta = delta;
            auto &trial = repetitions[action];
            ++trial.first;
            if (changed)
                ++trial.second;
        }
        const auto transitions = double(values.size() - 1);
        // Both axis orientations are legitimate. State explicitly which sign won.
        const auto signSupport = double(std::max(agree, oppose)) / std::max(1U, positive + negative);
        const auto stillSupport = still ? double(stable) / still : 0;
        for (const auto &[action, trial] : repetitions) {
            static_cast<void>(action);
            if (trial.first >= 2 && (trial.second == 0 || trial.second == trial.first))
                ++repeated;
        }
        double score = weights.still * stillSupport;
        if (meaning == Meaning::camera)
            score += weights.direction * double(cameraChanges) / transitions;
        else if (meaning == Meaning::state)
            score += weights.direction * double(eventChanges) / std::max(1U, events);
        else
            score += weights.direction * signSupport + weights.reverse * (positive && negative ? 1 : 0) -
                     weights.direction * double(cameraChanges) / transitions;
        score += weights.repetition * std::min(1.0, double(repeated) / 3);
        if (moving)
            score += weights.smoothness / (1 + acceleration / std::max(1e-12, magnitude));
        if (!moving)
            score -= weights.direction;
        if (still && stable < still)
            candidate.contradictions.push_back(
                "Changed during still/wall/pause observations; possible timer, camera or unrelated state");
        if (cameraChanges && meaning != Meaning::camera)
            candidate.contradictions.push_back(
                "Changed during camera-only action; world/screen/camera interpretation unresolved");
        candidate.evidence.push_back(std::to_string(values.size()) +
                                     " frame-stamped numeric samples; total change magnitude " +
                                     std::to_string(magnitude));
        candidate.evidence.push_back("Directional agreement " + std::to_string(agree) + ", opposite orientation " +
                                     std::to_string(oppose) + ", stable still samples " + std::to_string(stable) + "/" +
                                     std::to_string(still));
        if (positive && negative)
            candidate.evidence.push_back("Both movement directions observed; reversibility supported");
        if (repeated)
            candidate.evidence.push_back("Repeated action consistency in " + std::to_string(repeated) + " labels");
        // Correlate deltas against at most 64 hardware references. Identity here
        // is a source slot/draw reference, never a persistent gameplay ID.
        double bestCorrelation{};
        std::string bestReference;
        unsigned close{};
        if ((meaning == Meaning::horizontal || meaning == Meaning::vertical || meaning == Meaning::depth) &&
            usable.size() >= 4) {
            for (const auto &ref : paths) {
                std::vector<double> a, b;
                for (unsigned i = 1; i < usable.size(); ++i) {
                    const auto previous = ref.values.find(usable[i - 1]);
                    const auto current = ref.values.find(usable[i]);
                    if (previous == ref.values.end() || current == ref.values.end())
                        continue;
                    const auto delta = current->second - previous->second;
                    a.push_back(values[i] - values[i - 1]);
                    b.push_back(meaning == Meaning::horizontal ? delta.x
                                : meaning == Meaning::vertical ? delta.y
                                                               : delta.z);
                }
                if (a.size() < 3)
                    continue;
                const auto ma = std::accumulate(a.begin(), a.end(), 0.0) / a.size(),
                           mb = std::accumulate(b.begin(), b.end(), 0.0) / b.size();
                double aa{}, bb{}, ab{};
                for (unsigned i = 0; i < a.size(); ++i) {
                    const auto x = a[i] - ma, y = b[i] - mb;
                    aa += x * x;
                    bb += y * y;
                    ab += x * y;
                }
                if (aa <= 1e-12 || bb <= 1e-12)
                    continue;
                const auto correlation = std::abs(ab / std::sqrt(aa * bb));
                if (correlation > bestCorrelation + .02) {
                    bestCorrelation = correlation;
                    bestReference = ref.identity;
                    close = 1;
                } else if (std::abs(correlation - bestCorrelation) <= .02)
                    ++close;
            }
            score += weights.graphics * bestCorrelation;
            if (!bestReference.empty()) {
                candidate.evidence.push_back("Graphics delta correlation " + std::to_string(bestCorrelation) +
                                             " with " + bestReference + " (64-reference budget)");
                if (close > 1)
                    candidate.contradictions.push_back("Multiple graphics references have similar motion correlation");
            }
        }
        candidate.evidence.push_back("Screen alignment and causal identity require separate verification");
        if (search.count() > maximum)
            candidate.contradictions.push_back("Ranking row limit reached; refine scan to evaluate all survivors");
        static constexpr std::array meanings{"horizontal coordinate", "vertical coordinate",
                                             "depth coordinate",      "camera-related value",
                                             "health-related value",  "state/animation-related value"};
        candidate.meaning = meanings[static_cast<unsigned>(meaning)];
        candidate.score = score;
        candidate.review = Review::inferred;
        ranked.push_back(std::move(candidate));
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) {
        if (a.score != b.score)
            return a.score > b.score;
        return a.offset < b.offset;
    });
    return ranked;
}
void review(Candidate &candidate, Review status, std::string notes) {
    require(status == Review::userVerified || status == Review::rejected || status == Review::candidate ||
                status == Review::inferred,
            "Automatic validation cannot be assigned by a review action");
    require(!notes.empty() && notes.size() <= 512, "Review requires bounded evidence notes");
    candidate.review = status;
    candidate.notes = std::move(notes);
}
AlignmentResult validateAlignment(Candidate &candidate, std::span<const AlignmentSample> samples, double tolerance,
                                  unsigned minimum) {
    require(samples.size() <= 256 && minimum >= 3 && minimum <= 256 && std::isfinite(tolerance) && tolerance >= 0,
            "Invalid alignment validation bounds");
    AlignmentResult result;
    std::set<std::uint64_t> frames;
    std::set<std::string> values;
    try {
        for (const auto &sample : samples) {
            require(sample.snapshot && sample.snapshot->context == candidate.context && !sample.reference.empty() &&
                        sample.reference.size() <= 512,
                    "Alignment reference context/evidence missing");
            require(frames.insert(sample.snapshot->frame).second, "Duplicate alignment frame");
            const auto region = std::ranges::find(sample.snapshot->regions, candidate.region, &RegionImage::identity);
            require(region != sample.snapshot->regions.end(), "Alignment region identity differs");
            const auto value = interpret(sample.snapshot->view(candidate.region.id, candidate.offset,
                                                               candidate.encoding.width, candidate.region.bank),
                                         candidate.encoding);
            require(value.has_value(), "Alignment scalar unavailable");
            const auto a = number(*value), b = number(sample.expected);
            require(a && b, "Alignment requires numeric references");
            result.maximumError = std::max(result.maximumError, std::abs(*a - *b));
            require(compare(*value, sample.expected, tolerance) == 0, "Held-out alignment exceeded tolerance");
            values.insert(valueText(sample.expected));
            ++result.compared;
        }
        require(result.compared >= minimum && values.size() >= 2,
                "Alignment requires multiple changing held-out frames");
        result.passed = true;
        result.reason = "Numeric alignment validated across " + std::to_string(result.compared) +
                        " independent reference frames; semantic identity remains authored";
        candidate.review = Review::automaticallyValidated;
        candidate.evidence.push_back(result.reason + "; max error " + std::to_string(result.maximumError) +
                                     "; reference " + samples.front().reference);
    } catch (const std::exception &error) {
        result.reason = error.what();
        candidate.contradictions.push_back("Alignment validation failed: " + result.reason);
        if (candidate.review == Review::automaticallyValidated)
            candidate.review = Review::inferred;
    }
    return result;
}
PointerResult follow(const Snapshot &snapshot, Location location, std::span<const PointerStep> steps,
                     unsigned maximumDepth) {
    PointerResult result;
    std::set<std::tuple<std::string, std::uint64_t, std::optional<unsigned>>> visited;
    if (maximumDepth > 8 || steps.size() > maximumDepth) {
        result.reason = "Pointer depth exceeds limit";
        return result;
    }
    try {
        for (const auto &step : steps) {
            if (!visited.emplace(location.region, location.offset, location.bank).second) {
                result.reason = "Cyclic pointer chain";
                return result;
            }
            result.path.push_back(location);
            auto encoding = step.encoding;
            require(encoding.kind == ValueKind::unsignedInteger && encoding.scale == 1 && encoding.bias == 0,
                    "Pointer storage must be an unsigned integer");
            const auto value =
                interpret(snapshot.view(location.region, location.offset, encoding.width, location.bank), encoding);
            require(value.has_value(), "Unreadable pointer");
            const auto raw = integer(*value);
            require(raw.has_value(), "Invalid pointer word");
            auto address = *raw & step.addressMask;
            if (step.displacement >= 0) {
                const auto add = std::uint64_t(step.displacement);
                require(address <= UINT64_MAX - add, "Pointer addition overflow");
                address += add;
            } else {
                const auto subtract = std::uint64_t(-(step.displacement + 1)) + 1;
                require(address >= subtract, "Pointer subtraction underflow");
                address -= subtract;
            }
            require(address >= step.targetBase, "Pointer below target address base");
            location = {step.targetRegion, address - step.targetBase, step.bank};
            snapshot.view(location.region, location.offset, 1, location.bank);
        }
        require(visited.emplace(location.region, location.offset, location.bank).second, "Cyclic pointer chain");
        result.path.push_back(location);
        result.location = location;
    } catch (const std::exception &error) {
        result.reason = error.what();
    }
    return result;
}
std::vector<Location> pointerCandidates(const Snapshot &snapshot, const SearchSpec &spec, const Location &target,
                                        const PointerStep &step, unsigned maximum) {
    validate(step.encoding);
    require(spec.alignment && maximum && maximum <= 4096 && spec.size <= 65536ULL * spec.alignment,
            "Pointer scan exceeds bounded window");
    snapshot.view(spec.region, spec.offset, std::size_t(spec.size), spec.bank);
    std::vector<Location> out;
    for (std::uint64_t delta = 0; delta + step.encoding.width <= spec.size; delta += spec.alignment) {
        Location at{spec.region, spec.offset + delta, spec.bank};
        const auto resolved = follow(snapshot, at, std::span(&step, 1));
        if (resolved.location == target) {
            out.push_back(at);
            if (out.size() == maximum)
                break;
        }
    }
    return out;
}
std::vector<StructureCandidate> discoverStrides(const Snapshot &snapshot, std::string_view region,
                                                std::span<const std::uint64_t> offsets, unsigned minimum,
                                                unsigned maximum, unsigned maxCount) {
    require(offsets.size() <= 4096 && minimum && minimum <= maximum && maximum <= 4096 && maxCount >= 3 &&
                maxCount <= 256,
            "Structure search exceeds limits");
    std::set<std::uint64_t> sorted(offsets.begin(), offsets.end());
    std::vector<StructureCandidate> results;
    for (unsigned stride = minimum; stride <= maximum; ++stride) {
        unsigned best{};
        std::uint64_t start{};
        for (auto at : sorted) {
            if (at >= stride && sorted.contains(at - stride))
                continue;
            unsigned count = 1;
            while (count < maxCount && at <= UINT64_MAX - std::uint64_t(count) * stride &&
                   sorted.contains(at + std::uint64_t(count) * stride))
                ++count;
            if (count > best) {
                best = count;
                start = at;
            }
        }
        if (best < 3)
            continue;
        try {
            snapshot.view(region, start, std::size_t(best - 1) * stride + 1);
            ArrayLayout layout;
            layout.base = {std::string(region), start, {}};
            layout.count = best;
            layout.stride = stride;
            layout.fields.push_back({"candidate", 0, {}});
            results.push_back({std::move(layout),
                               double(best) / (best + 1),
                               {"Repeated candidate spacing across " + std::to_string(best) + " slots",
                                "Stride evidence only; fields, activity and persistent identity remain unverified"}});
        } catch (const std::exception &) {
        }
    }
    std::stable_sort(results.begin(), results.end(), [](const auto &a, const auto &b) {
        if (a.score != b.score)
            return a.score > b.score;
        return a.layout.stride < b.layout.stride;
    });
    if (results.size() > 64)
        results.resize(64);
    return results;
}
std::vector<ObjectObservation> inspectArray(const Snapshot &snapshot, const ArrayLayout &layout, const Limits &limits) {
    require(layout.count && layout.count <= std::min(256U, limits.objects) && layout.stride && layout.stride <= 65536 &&
                layout.fields.size() <= 32,
            "Array layout exceeds limits");
    require(std::uint64_t(layout.count) * layout.stride <= UINT64_MAX - layout.base.offset, "Array address overflow");
    snapshot.view(layout.base.region, layout.base.offset, std::size_t(layout.count) * layout.stride, layout.base.bank);
    std::set<std::string> names;
    for (const auto &field : layout.fields) {
        validate(field.encoding);
        require(names.insert(field.name).second && field.offset <= layout.stride &&
                    field.encoding.width <= layout.stride - field.offset,
                "Invalid/repeated array field");
    }
    std::vector<ObjectObservation> out;
    unsigned reads{};
    for (unsigned i = 0; i < layout.count; ++i) {
        ObjectObservation object;
        const auto at = layout.base.offset + std::uint64_t(i) * layout.stride;
        object.source =
            layout.base.region + "/" + std::to_string(layout.base.bank.value_or(0)) + "/" + std::to_string(at);
        object.review = layout.review;
        std::map<std::string, Value> values;
        for (const auto &field : layout.fields) {
            require(++reads <= limits.reads, "Array read budget exhausted");
            const auto v =
                interpret(snapshot.view(layout.base.region, at + field.offset, field.encoding.width, layout.base.bank),
                          field.encoding);
            require(v.has_value(), "Array contains invalid/nonfinite field");
            values.emplace(field.name, *v);
        }
        if (!layout.identityField.empty()) {
            require(values.contains(layout.identityField), "Identity field missing");
            if (layout.review == Review::userVerified || layout.review == Review::automaticallyValidated)
                object.verifiedId = integer(values.at(layout.identityField));
        }
        if (!layout.activeField.empty()) {
            require(values.contains(layout.activeField), "Activity field missing");
            const auto value = number(values.at(layout.activeField));
            require(value.has_value(), "Activity field is not numeric");
            object.active = (*value == layout.activeEquals) != layout.invertActive;
        }
        const auto coordinate = [&](const char *name) {
            const auto value = values.find(name);
            if (value == values.end())
                return 0.F;
            const auto n = number(value->second);
            require(n && std::abs(*n) <= 1e8, "Object coordinate out of bounds");
            return float(*n);
        };
        object.position = {coordinate("x"), coordinate("y"), coordinate("z")};
        if (const auto appearance = values.find("appearance"); appearance != values.end())
            object.appearance = valueText(appearance->second);
        if (const auto type = values.find("type"); type != values.end())
            object.classification = valueText(type->second);
        out.push_back(std::move(object));
    }
    return out;
}
void ObjectTracker::update(std::uint64_t frame, std::span<const ObjectObservation> observations, float radius,
                           unsigned grace, bool predictMotion) {
    require(observations.size() <= 256 && std::isfinite(radius) && radius > 0 && grace <= 120,
            "Invalid tracking bounds");
    require(!frame_ || frame > *frame_, "Tracking frame must increase");
    frame_ = frame;
    std::vector<bool> used(tracks_.size());
    std::vector<Track> added;
    std::map<std::uint64_t, unsigned> counts;
    std::vector<const ObjectObservation*> ordered;
    for (const auto &object : observations)
        if (object.active) {
            require(std::isfinite(object.position.x) && std::isfinite(object.position.y) &&
                        std::isfinite(object.position.z), "Nonfinite track position");
            ordered.push_back(&object);
            if (object.verifiedId) ++counts[*object.verifiedId];
        }
    // Canonical births and a single frame-wide set of candidate edges keep
    // association independent of draw/OAM iteration order. Source slots remain
    // a small supporting cue, never an authoritative object identity.
    std::ranges::sort(ordered, [](const auto* a, const auto* b) {
        return std::tie(a->verifiedId,a->source,a->appearance,a->classification,a->space,
                        a->position.x,a->position.y,a->position.z,a->review) <
               std::tie(b->verifiedId,b->source,b->appearance,b->classification,b->space,
                        b->position.x,b->position.y,b->position.z,b->review);
    });
    struct Edge { double cost; std::size_t object, track; };
    std::vector<Edge> edges;
    std::vector<bool> contested(tracks_.size());
    std::vector<bool> ambiguous(ordered.size());
    std::vector<std::vector<std::uint64_t>> alternatives(ordered.size());
    std::vector<std::optional<std::size_t>> matches(ordered.size());
    for (std::size_t oi=0; oi<ordered.size(); ++oi) {
        const auto& object=*ordered[oi];
        if (object.verifiedId && counts[*object.verifiedId] > 1) {
            ambiguous[oi]=true;
            continue;
        }
        for (std::size_t i = 0; i < tracks_.size(); ++i) {
            const auto &track = tracks_[i];
            if (track.removed || track.object.space != object.space)
                continue;
            double cost = distance(track.object.position+(predictMotion?track.velocity*float(frame-track.last):Vec3{}), object.position);
            if (object.verifiedId || track.object.verifiedId) {
                // Unlabelled effects cannot steal a reviewed semantic track,
                // even when they precede the labelled observation in a frame.
                if (!object.verifiedId || object.verifiedId != track.object.verifiedId)
                    continue;
                cost = 0;
            } else {
                if (cost > radius)
                    continue;
                if (track.object.appearance != object.appearance)
                    cost += radius * .5;
                if (track.object.source == object.source)
                    cost *= .9;
            }
            edges.push_back({cost,oi,i});
        }
    }
    std::ranges::sort(edges, [](const Edge& a,const Edge& b) {
        return std::tie(a.cost,a.object,a.track)<std::tie(b.cost,b.object,b.track);
    });
    // Resolve the strongest available edges first. Equally supported competing
    // instances remain ambiguous; iteration order must not break those ties.
    std::vector<unsigned> objectDegree(ordered.size()), trackDegree(tracks_.size());
    std::vector<std::size_t> eligible;
    for (std::size_t begin=0; begin<edges.size();) {
        std::size_t end=begin+1;
        while (end<edges.size() && edges[end].cost-edges[begin].cost<=1e-5) ++end;
        const auto available=[&](const Edge& e) {
            return !matches[e.object] && !ambiguous[e.object] && !used[e.track] && !contested[e.track];
        };
        eligible.clear();
        for (std::size_t e=begin;e<end;++e)
            if (available(edges[e])) {
                eligible.push_back(e);
                ++objectDegree[edges[e].object]; ++trackDegree[edges[e].track];
            }
        for (const auto e : eligible) {
            const auto& edge=edges[e];
            if (objectDegree[edge.object]>1 || trackDegree[edge.track]>1) {
                ambiguous[edge.object]=true;
                contested[edge.track]=true;
                alternatives[edge.object].push_back(tracks_[edge.track].id);
            } else {
                matches[edge.object]=edge.track;
                used[edge.track]=true;
            }
        }
        for (std::size_t e=begin;e<end;++e) {
            objectDegree[edges[e].object]=0;
            trackDegree[edges[e].track]=0;
        }
        begin=end;
    }
    for (std::size_t oi=0;oi<ordered.size();++oi) {
        const auto& object=*ordered[oi];
        if (matches[oi]) {
            auto &track = tracks_[*matches[oi]];
            track.velocity=(object.position-track.object.position)*(1.F/float(frame-track.last));
            track.object = object;
            track.last = frame;
            track.missed = 0;
            track.ambiguous = false;
            track.alternatives.clear();
        } else {
            Track track;
            track.id = next_++;
            track.first = track.last = frame;
            track.object = object;
            track.ambiguous = ambiguous[oi];
            track.alternatives=std::move(alternatives[oi]);
            added.push_back(std::move(track));
        }
    }
    for (std::size_t i = 0; i < tracks_.size(); ++i)
        if (!used[i] && !tracks_[i].removed) {
            if (++tracks_[i].missed > grace)
                tracks_[i].removed = true;
        }
    tracks_.insert(tracks_.end(), std::make_move_iterator(added.begin()), std::make_move_iterator(added.end()));
    if (tracks_.size() > 1024) {
        std::erase_if(tracks_, [](const auto &t) { return t.removed; });
        require(tracks_.size() <= 1024, "Active tracking resource limit reached");
    }
}
std::vector<GraphicsReference> references(const GraphicsFrameState &frame) {
    require(frame.sprites.size() <= 1024 && frame.layers.size() <= 16, "Graphics observation exceeds limits");
    std::vector<GraphicsReference> result;
    for (const auto &sprite : frame.sprites)
        if (!sprite.hidden) {
            GraphicsReference ref;
            ref.kind = GraphicsReference::Kind::sprite;
            ref.identity = "sprite/" + std::to_string(sprite.slot);
            ref.source = "pattern/" + std::to_string(sprite.patternBank) + "/" + std::to_string(sprite.pattern);
            ref.position = {float(sprite.x), float(sprite.y), 0};
            ref.space = CoordinateSpace::screen;
            ref.appearanceSignature = signature(std::array<std::int64_t, 5>{
                sprite.patternBank, sprite.pattern, sprite.palette, sprite.width, sprite.height});
            const auto bank = std::ranges::find(frame.patterns, sprite.patternBank, &PatternBank::id);
            if (bank != frame.patterns.end() && bank->bitsPerPixel && bank->bitsPerPixel <= 8) {
                const auto bytes = bank->bitsPerPixel * 8U;
                const auto at = std::size_t(sprite.pattern) * bytes;
                if (at <= bank->bytes.size() && bytes <= bank->bytes.size() - at)
                    ref.appearanceSignature ^= contentDigest(std::span(bank->bytes).subspan(at, bytes));
            }
            if (sprite.palette < frame.palettes.size()) {
                const auto &colors = frame.palettes[sprite.palette].colors;
                require(colors.size() <= 4096, "Palette signature budget exceeded");
                ref.appearanceSignature ^= contentDigest(std::as_bytes(std::span(colors)));
            }
            ref.appearanceSignature ^= sprite.flipX ? 0x12345678U : 0;
            ref.appearanceSignature ^= sprite.flipY ? 0x87654321U : 0;
            result.push_back(ref);
        }
    for (unsigned i = 0; i < frame.layers.size(); ++i) {
        const auto &layer = frame.layers[i];
        // A disabled plane contributes no visible graphics reference. Inactive
        // scroll registers can contain power-on noise (e.g. SNES BG3/BG4).
        // Its raw registers remain available through the memory capture API.
        if (!layer.visible)
            continue;
        GraphicsReference ref;
        ref.kind = GraphicsReference::Kind::tile;
        ref.identity = "layer/" + std::to_string(i);
        ref.source = layer.name;
        ref.position = {float(layer.scroll.x), float(layer.scroll.y), 0};
        ref.layer = i;
        result.push_back(std::move(ref));
    }
    return result;
}
std::vector<GraphicsReference> references(const Graphics3DFrame &frame, float quantization) {
    require(frame.draws.size() <= 256 && quantization > 0 && std::isfinite(quantization),
            "Invalid geometry reference bounds");
    std::vector<GraphicsReference> result;
    for (const auto &draw : frame.draws) {
        if (!draw.visible)
            continue;
        require(draw.mesh.vertices.size() <= 65536 && draw.mesh.indices.size() <= 196608,
                "Geometry signature budget exceeded");
        std::vector<std::array<std::int64_t, 3>> positions;
        positions.reserve(draw.mesh.vertices.size());
        for (const auto &v : draw.mesh.vertices) {
            const auto quantize = [&](float value) {
                require(std::isfinite(value) && std::abs(double(value) / quantization) < 1e12,
                        "Invalid signature coordinate");
                return std::int64_t(std::llround(value / quantization));
            };
            positions.push_back({quantize(v.position.x), quantize(v.position.y), quantize(v.position.z)});
        }
        // Canonical triangles retain connectivity while ignoring vertex/index ordering.
        require(draw.mesh.indices.size() % 3 == 0, "Signature requires triangle indices");
        std::vector<std::array<std::int64_t, 9>> triangles;
        for (std::size_t i = 0; i < draw.mesh.indices.size(); i += 3) {
            std::array<std::array<std::int64_t, 3>, 3> tri;
            for (unsigned j = 0; j < 3; ++j) {
                require(draw.mesh.indices[i + j] < positions.size(), "Signature index out of range");
                tri[j] = positions[draw.mesh.indices[i + j]];
            }
            std::sort(tri.begin(), tri.end());
            std::array<std::int64_t, 9> flat{};
            for (unsigned j = 0; j < 3; ++j)
                std::copy(tri[j].begin(), tri[j].end(), flat.begin() + j * 3);
            triangles.push_back(flat);
        }
        std::sort(triangles.begin(), triangles.end());
        std::vector<std::int64_t> shape{std::int64_t(triangles.size())};
        for (const auto &triangle : triangles)
            shape.insert(shape.end(), triangle.begin(), triangle.end());
        GraphicsReference ref;
        ref.kind = GraphicsReference::Kind::geometry;
        ref.identity = draw.geometry;
        ref.source = draw.texture;
        ref.position = draw.model.position;
        ref.space = frame.modelQualification ? CoordinateSpace::model : CoordinateSpace::world;
        if(!frame.modelQualification)ref.semanticId = draw.source;
        ref.shapeSignature = signature(shape);
        ref.appearanceSignature = contentDigest(std::as_bytes(std::span(draw.texture)));
        result.push_back(std::move(ref));
    }
    for (const auto &p : frame.primitives) {
        if (result.size() >= 1024)
            break;
        GraphicsReference ref;
        ref.kind = GraphicsReference::Kind::geometry;
        ref.identity = "screen-primitive/" + std::to_string(p.order);
        ref.source = p.texture;
        ref.position = {p.positions[0].x, p.positions[0].y, 0};
        ref.space = CoordinateSpace::screen;
        ref.command = p.commandWord;
        result.push_back(std::move(ref));
    }
    return result;
}
std::vector<Association> associate(std::span<const Track> tracks, std::span<const GraphicsReference> graphics,
                                   CoordinateSpace space, float tolerance) {
    require(tracks.size() <= 1024 && graphics.size() <= 4096 && std::isfinite(tolerance) && tolerance > 0,
            "Association bounds exceeded");
    std::vector<Association> out;
    for (const auto &track : tracks) {
        if (track.removed || track.missed || track.object.space != space)
            continue;
        Association association;
        association.track = track.id;
        double best = tolerance;
        for (const auto &g : graphics) {
            if (g.space != space)
                continue;
            const auto error = distance(g.position, track.object.position);
            if (error < best - 1e-5) {
                best = error;
                association.graphics = {g.identity};
            } else if (error <= best + 1e-5)
                association.graphics.push_back(g.identity);
        }
        association.error = best;
        association.ambiguous = association.graphics.size() > 1 || track.ambiguous;
        association.score = association.graphics.empty() ? 0 : 1 - best / tolerance;
        association.evidence =
            association.graphics.empty()
                ? "No graphics in the same coordinate space within tolerance"
                : "Spatial proximity only; persistent identity and camera compensation are not established";
        out.push_back(std::move(association));
    }
    return out;
}
std::vector<GraphicsReference> groupSprites(std::span<const GraphicsReference> refs, std::span<const std::string> ids,
                                            float separation, std::string groupId) {
    require(!ids.empty() && ids.size() <= 64 && groupId.size() <= 128 && std::isfinite(separation) && separation > 0,
            "Invalid authored sprite group");
    GraphicsReference group;
    group.identity = std::move(groupId);
    group.source = "authored sprite composition";
    unsigned count{};
    for (const auto &id : ids) {
        const auto i = std::ranges::find(refs, id, &GraphicsReference::identity);
        require(i != refs.end() && i->kind == GraphicsReference::Kind::sprite && i->space == CoordinateSpace::screen,
                "Sprite group member unavailable");
        if (count)
            require(distance(group.position * (1.F / count), i->position) <= separation,
                    "Sprite group separation exceeds authored bound");
        group.position = group.position + i->position;
        group.appearanceSignature ^= i->appearanceSignature;
        ++count;
    }
    group.position = group.position * (1.F / count);
    return {group};
}
AnimationPattern analyzeAnimation(std::span<const AnimationTransition> samples) {
    require(samples.size() <= 4096, "Animation timeline limit exceeded");
    AnimationPattern result;
    for (const auto &sample : samples) {
        require(sample.state.size() <= 128 && sample.graphics.size() <= 256 && sample.action.size() <= 128,
                "Animation annotation too long");
        require(result.transitions.empty() || sample.frame > result.transitions.back().frame,
                "Animation frames must increase");
        if (result.transitions.empty() || sample.state != result.transitions.back().state ||
            sample.graphics != result.transitions.back().graphics)
            result.transitions.push_back(sample);
    }
    const auto &t = result.transitions;
    for (unsigned period = 1; period * 2 <= t.size(); ++period) {
        bool same = true;
        for (unsigned i = 0; i < period; ++i) {
            same &= t[i].state == t[i + period].state && t[i].graphics == t[i + period].graphics;
            if (i + 1 < period)
                same &= t[i + 1].frame - t[i].frame == t[i + period + 1].frame - t[i + period].frame;
        }
        if (same) {
            result.period = period;
            break;
        }
    }
    result.oneShot =
        !result.period && t.size() >= 3 && t.front().state == t.back().state && t.front().graphics == t.back().graphics;
    if (t.size() > 1)
        result.review = Review::inferred;
    return result;
}
} // namespace mrr::analysis
