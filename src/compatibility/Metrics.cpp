// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"
#include <ModernRetro3dRenderer/Camera.hpp>
#include <numeric>

namespace mrr::compatibility {
using namespace detail;
namespace {
double distance(Vec3 a, Vec3 b) {
    const auto d = a - b;
    return std::sqrt(dot(d, d));
}
void metric(Evaluation &e, std::string key, std::optional<double> value, std::string unit = "count",
            std::string reference = "verified source observation",
            std::string unavailable = "Reference/observation unavailable") {
    e.metrics.push_back(
        {std::move(key), std::move(unit), std::move(reference), value ? std::string{} : std::move(unavailable), value});
}
void issue(Evaluation &e, std::string code, std::string subsystem, std::string summary,
           Severity severity = Severity::invalid, std::string source = {}) {
    Issue i;
    i.code = std::move(code);
    i.subsystem = std::move(subsystem);
    i.summary = std::move(summary);
    i.severity = severity;
    i.source = std::move(source);
    i.hypothesis = false;
    e.issues.push_back(std::move(i));
}
void append(Evaluation &a, Evaluation b) {
    a.metrics.insert(a.metrics.end(), std::make_move_iterator(b.metrics.begin()),
                     std::make_move_iterator(b.metrics.end()));
    a.issues.insert(a.issues.end(), std::make_move_iterator(b.issues.begin()), std::make_move_iterator(b.issues.end()));
}
bool finite(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
ReferenceObject sourceObject(const ObjectState &o) {
    ReferenceObject r;
    r.id = *o.id;
    r.position = o.transform.position;
    r.rotation = o.transform.rotation;
    r.visible = o.visible;
    return r;
}
const Binding *bindingFor(const Manifest &m, const ObjectState &o) {
    const Binding *selected{};
    for (const auto &b : m.bindings)
        if ((!b.object || o.id == b.object) && (!b.type || o.type == *b.type)) {
            if (!selected || b.object)
                selected = &b;
        }
    return selected;
}
} // namespace
Evaluation compareObjects(std::span<const ReferenceObject> expected, std::span<const PresentedObject> observed,
                          const Tolerances &tolerances) {
    demand(expected.size() <= 512 && observed.size() <= 1024, "Object comparison budget exceeded");
    Evaluation result;
    unsigned tp{}, fp{}, fn{}, duplicates{}, wrongClass{}, wrongAnimation{}, wrongDirection{};
    double maxPosition{}, maxRotation{}, maxScale{}, maxTiming{}, maxBounds{};
    unsigned positions{}, rotations{}, scales{}, timings{}, classifications{}, animations{}, directions{}, bounds{};
    std::set<ObjectId> truth;
    for (const auto &ref : expected) {
        demand(truth.insert(ref.id).second, "Duplicate verified reference ID");
        std::vector<const PresentedObject *> matches;
        for (const auto &o : observed)
            if (o.source == ref.id && o.visible)
                matches.push_back(&o);
        const bool visible = ref.visible.value_or(true);
        if (!visible) {
            if (!matches.empty()) {
                fp += unsigned(matches.size());
                issue(result, "object.stale-visible", "tracking",
                      "Removed/invisible source still has visible presentation", Severity::invalid,
                      std::to_string(ref.id));
            }
            continue;
        }
        if (matches.empty()) {
            ++fn;
            issue(result, "object.missing", "reconstruction", "Expected visible object has no presentation",
                  Severity::invalid, std::to_string(ref.id));
            continue;
        }
        ++tp;
        if (matches.size() > 1) {
            duplicates += unsigned(matches.size() - 1);
            fp += unsigned(matches.size() - 1);
            issue(result, "replacement.duplicate", "replacement",
                  "Multiple visible instances claim the same verified source", Severity::invalid,
                  std::to_string(ref.id));
        }
        const auto &o = *matches.front();
        if (ref.bounds) {
            if (o.bounds) {
                ++bounds;
                const auto error =
                    std::max(distance(ref.bounds->min, o.bounds->min), distance(ref.bounds->max, o.bounds->max));
                maxBounds = std::max(maxBounds, error);
                if (!std::isfinite(error) || error > tolerances.position)
                    issue(result, "geometry.bounds", "reconstruction",
                          "World bounds differ from the explicit reference", Severity::invalid, std::to_string(ref.id));
            } else
                issue(result, "geometry.bounds-unavailable", "reconstruction",
                      "Explicit bounds reference has no observed bounds", Severity::blocking, std::to_string(ref.id));
        }
        if (ref.position) {
            ++positions;
            const auto error = distance(*ref.position, o.transform.position);
            if (!std::isfinite(error)) {
                issue(result, "object.invalid-transform", "reconstruction", "Nonfinite presentation transform",
                      Severity::invalid, std::to_string(ref.id));
            } else {
                maxPosition = std::max(maxPosition, error);
                if (error > tolerances.position)
                    issue(result, "object.position", "reconstruction",
                          "Position exceeds authored world-space tolerance", Severity::invalid, std::to_string(ref.id));
            }
        }
        if (ref.rotation) {
            ++rotations;
            const auto d = *ref.rotation - o.transform.rotation;
            const auto error = std::sqrt(std::pow(std::remainder(d.x, 6.28318530718), 2) +
                                         std::pow(std::remainder(d.y, 6.28318530718), 2) +
                                         std::pow(std::remainder(d.z, 6.28318530718), 2));
            maxRotation = std::max(maxRotation, error);
            if (error > tolerances.rotation)
                issue(result, "object.orientation", "reconstruction", "Orientation exceeds authored tolerance",
                      Severity::invalid, std::to_string(ref.id));
        }
        if (ref.scale) {
            ++scales;
            const auto error = distance(*ref.scale, o.transform.scale);
            maxScale = std::max(maxScale, error);
            if (error > tolerances.scale)
                issue(result, "object.scale", "replacement", "Scale exceeds authored reference tolerance",
                      Severity::invalid, std::to_string(ref.id));
        }
        if (ref.type && o.classification) {
            ++classifications;
            if (*ref.type != *o.classification) {
                ++wrongClass;
                issue(result, "object.classification", "identification",
                      "Verified reference and independently classified asset disagree", Severity::invalid,
                      std::to_string(ref.id));
            }
        }
        if (ref.type && !o.classification)
            issue(result, "object.classification-unavailable", "identification",
                  "Explicit classification reference has no independent observed asset class", Severity::blocking,
                  std::to_string(ref.id));
        if (!ref.animation.empty()) {
            ++animations;
            if (o.clip != ref.animation) {
                ++wrongAnimation;
                issue(result, "animation.selection", "animation", "Observed clip differs from authored state mapping",
                      Severity::invalid, std::to_string(ref.id));
            }
        }
        if (ref.direction) {
            ++directions;
            if (o.direction != *ref.direction) {
                ++wrongDirection;
                issue(result, "animation.direction", "animation",
                      "Directional sprite differs from the authored reference", Severity::invalid,
                      std::to_string(ref.id));
            }
        }
        if (ref.animationFrame && o.animationFrame != *ref.animationFrame)
            issue(result, "animation.frame", "animation", "Animation sample index differs from reference",
                  Severity::invalid, std::to_string(ref.id));
        if (ref.animationSeconds && o.animationSeconds) {
            ++timings;
            const auto error = std::abs(*ref.animationSeconds - *o.animationSeconds);
            maxTiming = std::max(maxTiming, error);
            if (error > tolerances.animationSeconds)
                issue(result, "animation.clock", "animation", "Animation clock exceeds reference tolerance",
                      Severity::invalid, std::to_string(ref.id));
        }
        if (ref.animationSeconds && !o.animationSeconds)
            issue(result, "animation.clock-unavailable", "animation",
                  "Explicit animation clock reference has no observed presentation clock", Severity::blocking,
                  std::to_string(ref.id));
    }
    for (const auto &o : observed)
        if (o.source && o.visible && !truth.contains(*o.source)) {
            ++fp;
            issue(result, "object.unexpected", "identification", "Presentation has no corresponding verified reference",
                  Severity::invalid, std::to_string(*o.source));
        }
    metric(result, "detection.true-positive", tp);
    metric(result, "detection.false-positive", fp);
    metric(result, "detection.false-negative", fn);
    metric(result, "detection.duplicates", duplicates);
    metric(result, "detection.precision", tp + fp ? std::optional<double>(double(tp) / (tp + fp)) : std::nullopt,
           "ratio");
    metric(result, "detection.recall", tp + fn ? std::optional<double>(double(tp) / (tp + fn)) : std::nullopt, "ratio");
    metric(result, "position.maximum", positions ? std::optional<double>(maxPosition) : std::nullopt, "world units");
    metric(result, "rotation.maximum", rotations ? std::optional<double>(maxRotation) : std::nullopt, "radians");
    metric(result, "scale.maximum", scales ? std::optional<double>(maxScale) : std::nullopt, "world units");
    metric(result, "geometry.bounds-maximum", bounds ? std::optional<double>(maxBounds) : std::nullopt, "world units",
           "explicit world bounds reference");
    metric(result, "classification.incorrect", classifications ? std::optional<double>(wrongClass) : std::nullopt);
    metric(result, "animation.incorrect", animations ? std::optional<double>(wrongAnimation) : std::nullopt);
    metric(result, "direction.incorrect", directions ? std::optional<double>(wrongDirection) : std::nullopt);
    metric(result, "animation.clock-error", timings ? std::optional<double>(maxTiming) : std::nullopt, "seconds");
    return result;
}
Evaluation validateMemory(const analysis::Snapshot &snapshot, std::span<const MemoryRule> rules,
                          const analysis::Snapshot *previous) {
    demand(rules.size() <= 256, "Memory validation budget exceeded");
    Evaluation result;
    for (const auto &rule : rules) {
        auto location = rule.location;
        const auto report = [&](std::string code, std::string message, Severity severity) {
            issue(result, std::move(code), "memory", std::move(message), severity, rule.id);
        };
        if (!rule.pointers.empty()) {
            const auto resolved = analysis::follow(snapshot, location, rule.pointers);
            if (!resolved.location) {
                report("memory.pointer-invalid", resolved.reason, Severity::invalid);
                metric(result, "memory.mapping." + rule.id, std::nullopt, "value", "bounded pointer chain",
                       resolved.reason);
                continue;
            }
            location = *resolved.location;
        }
        const auto region =
            std::ranges::find_if(snapshot.regions, [&](const auto &r) { return r.identity.id == location.region; });
        if (region != snapshot.regions.end() && location.bank && region->identity.bank != *location.bank) {
            report("memory.bank-mismatch", "Selected bank differs from mapping metadata", Severity::invalid);
            continue;
        }
        const auto safeView = [](const analysis::Snapshot &s, const analysis::Location &l, std::size_t bytes) {
            try {
                return s.view(l.region, l.offset, bytes, l.bank);
            } catch (const std::exception &) {
                return std::span<const std::byte>{};
            }
        };
        const auto view = safeView(snapshot, location, rule.encoding.width);
        const auto value = view.empty() ? std::optional<analysis::Value>{} : analysis::interpret(view, rule.encoding);
        const auto number = value ? analysis::number(*value) : std::nullopt;
        if (!number) {
            report("memory.unavailable", "Mapped range/encoding is invalid or bytes were not captured",
                   Severity::invalid);
            metric(result, "memory.mapping." + rule.id, std::nullopt, "value", "declared encoding/window",
                   "Memory bytes unavailable or invalid range");
            continue;
        }
        metric(result, "memory.mapping." + rule.id, *number, "value",
               "declared region/bank/encoding; not an inferred root cause");
        const auto severity = rule.strict ? Severity::invalid : Severity::suspicious;
        if ((rule.minimum && *number < *rule.minimum) || (rule.maximum && *number > *rule.maximum))
            report("memory.range", "Value violates game-specific range; signedness/scale/address are possible causes",
                   severity);
        if (!rule.enumeration.empty() && std::ranges::none_of(rule.enumeration, [&](double expected) {
                return std::abs(expected - *number) < 1e-8;
            }))
            report("memory.enumeration", "State is outside the authored enumeration", severity);
        if (rule.signature) {
            const auto bytes = safeView(snapshot, location, rule.signatureBytes);
            if (bytes.size() != rule.signatureBytes || analysis::contentDigest(bytes) != *rule.signature)
                report("memory.structure-signature",
                       "Structure signature or extent differs from the authored reference", Severity::invalid);
        }
        if (previous && rule.maximumDelta) {
            const auto old = analysis::interpret(safeView(*previous, location, rule.encoding.width), rule.encoding);
            const auto prior = old ? analysis::number(*old) : std::nullopt;
            if (prior && std::abs(*number - *prior) > *rule.maximumDelta)
                report("memory.continuity",
                       "Movement/value change exceeds game-specific threshold; transition may be legitimate", severity);
        }
    }
    return result;
}
Evaluation evaluateFrame(const Manifest &manifest, const Frame &frame, const Frame *previous) {
    Evaluation result;
    result.metrics = frame.measurements;
    const auto *reference = [&]() -> const Checkpoint * {
        const auto i = std::ranges::find(manifest.references, frame.step, &Checkpoint::frame);
        return i == manifest.references.end() ? nullptr : &*i;
    }();
    if(reference&&!reference->scene.empty()) {
        const bool matches=frame.decoded&&frame.decoded->sceneId==reference->scene;
        metric(result,"decoded.scene-match",double(matches),"match","Independent declared scene checkpoint; no broader scene or progression coverage");
        if(!matches)issue(result,"decoded.scene","decoding","Declared scene reference differs or the decoder observation is unavailable",frame.decoded?Severity::invalid:Severity::blocking);
    }
    if (frame.backendFrame != frame.videoFrame && frame.videoFrame)
        issue(result, "frame.video-association", "timing", "Native video and backend frame identifiers differ");
    if (frame.snapshot && frame.snapshot->frame != frame.backendFrame)
        issue(result, "frame.memory-association", "timing", "Memory capture and backend frame identifiers differ");
    // Native 3D decoders expose the ROM's committed simulation tick as number.
    // Their immutable geometry packet carries the adapter frame association.
    if (frame.decoded &&
        (frame.decoded->geometry ? frame.decoded->geometry->sourceFrame : frame.decoded->number) != frame.backendFrame)
        issue(result, "frame.semantic-association", "timing", "Decoded objects and backend frame identifiers differ");
    if (!frame.memoryUnavailable.empty())
        issue(result, "memory.capture-unavailable", "memory", frame.memoryUnavailable, Severity::blocking);
    if (frame.fallback)
        issue(result, "graphics.source-fallback", "extraction",
              frame.graphicsReason.empty() ? "Native video retained because qualified reconstruction is unavailable"
                                           : frame.graphicsReason,
              manifest.allowSourceFallback ? Severity::information : Severity::invalid);
    if (frame.unsupportedPrimitives)
        issue(result, "graphics.unsupported-commands", "extraction",
              "Capture reports unsupported graphics commands; coverage is partial",
              manifest.allowSourceFallback ? Severity::information : Severity::suspicious);
    if (frame.invalidPrimitives)
        issue(result, "graphics.invalid-geometry", "extraction", "Capture contains invalid geometry");
    metric(result, "geometry.source-primitives",
           frame.extracted ? std::optional<double>(frame.sourcePrimitives) : std::nullopt);
    metric(result, "geometry.unsupported",
           frame.extracted ? std::optional<double>(frame.unsupportedPrimitives) : std::nullopt);
    metric(result, "geometry.invalid", frame.extracted ? std::optional<double>(frame.invalidPrimitives) : std::nullopt);
    metric(result, "memory.accounted", double(frame.accountedBytes), "bytes",
           "captured payload accounting; excludes allocator/emulator RSS");
    metric(result, "gpu.targets", frame.rendered ? std::optional<double>(double(frame.gpuBytes)) : std::nullopt,
           "bytes", "renderer-reported targets; not total driver allocation");
    if (frame.snapshot)
        append(result, validateMemory(*frame.snapshot, manifest.memoryRules,
                                      previous && previous->snapshot ? previous->snapshot.get() : nullptr));
    else
        for (const auto &rule : manifest.memoryRules)
            metric(result, "memory.mapping." + rule.id, std::nullopt, "value", "authored mapping",
                   "No snapshot available");
    std::vector<ReferenceObject> truth;
    if (reference && !reference->decodedObjects.empty()) {
        std::vector<PresentedObject> decoded;
        if (!frame.decoded)
            issue(result, "decoder-reference.unavailable", "memory",
                  "Explicit decoded-object reference has no decoded observation", Severity::blocking);
        if (frame.decoded)
            for (const auto &o : frame.decoded->objects) {
                PresentedObject sample;
                sample.source = o.id;
                sample.transform = o.transform;
                sample.visible = o.visible;
                sample.classification = o.type;
                if (o.actor)
                    sample.bounds = o.actor->bounds;
                if (o.animation) {
                    sample.clip = o.animation->clip;
                    sample.animationSeconds = o.animation->seconds;
                }
                decoded.push_back(std::move(sample));
            }
        auto comparison = compareObjects(reference->decodedObjects, decoded, manifest.tolerances);
        for (auto &m : comparison.metrics) {
            m.name = "decoder-reference." + m.name;
            m.reference = "Explicit independent decoder reference; authored aliases do not prove native identity";
        }
        for (auto &i : comparison.issues) {
            i.code = "decoder-reference." + i.code;
            i.subsystem = "memory";
            i.summary = "Decoded-object reference: " + i.summary;
        }
        append(result, std::move(comparison));
    }
    if (reference && !reference->objects.empty())
        truth = reference->objects;
    else if (frame.decoded && frame.scene) {
        for (const auto &object : frame.decoded->objects)
            if (object.id) {
                auto expected = sourceObject(object);
                const auto *binding = bindingFor(manifest, object);
                if (!binding && manifest.mode == "replacement") {
                    expected.position.reset();
                    expected.rotation.reset();
                }
                if (binding) {
                    if (binding->kind == "mesh")
                        expected.scale = object.transform.scale * binding->scale;
                    expected.position = object.transform.position + binding->offset;
                    if (binding->feet && object.actor)
                        expected.position->y += object.actor->bounds.min.y - object.transform.position.y;
                    if (binding->kind == "hide")
                        expected.visible = false;
                    if (!binding->clip.empty())
                        expected.animation = binding->clip;
                }
                truth.push_back(std::move(expected));
            }
    }
    if (!truth.empty() && frame.scene) {
        auto objects = compareObjects(truth, frame.presented, manifest.tolerances);
        append(result, std::move(objects));
    } else {
        if (reference && !reference->objects.empty() && !frame.scene)
            issue(result, "object.presentation-unavailable", "reconstruction",
                  "Explicit presentation reference has no reconstructed scene", Severity::blocking);
        metric(result, "position.maximum", std::nullopt, "world units", "independent source or authored reference",
               "Verified objects or usable presentation unavailable");
        metric(result, "detection.true-positive", std::nullopt);
    }
    std::optional<CameraState> expectedCamera = reference && reference->camera ? reference->camera
                                                : frame.decoded                ? frame.decoded->camera
                                                                               : std::nullopt;
    if (expectedCamera && !(reference && reference->camera)) {
        expectedCamera->eye = expectedCamera->eye + manifest.cameraOffset;
        if (manifest.cameraProjection)
            expectedCamera->projection = *manifest.cameraProjection;
        if (manifest.cameraFov)
            expectedCamera->verticalFov = *manifest.cameraFov;
        if (manifest.cameraHeight)
            expectedCamera->orthoHeight = *manifest.cameraHeight;
    }
    if (expectedCamera && frame.camera && frame.scene) {
        const double eye = distance(expectedCamera->eye, frame.camera->eye),
                     target = distance(expectedCamera->target, frame.camera->target);
        const auto error = std::max(eye, target);
        metric(result, "camera.position-error", error, "world units");
        const auto projection = std::max(std::abs(expectedCamera->verticalFov - frame.camera->verticalFov),
                                         std::abs(expectedCamera->orthoHeight - frame.camera->orthoHeight));
        metric(result, "camera.projection-error", double(projection), "projection units");
        if (error > manifest.tolerances.camera || expectedCamera->projection != frame.camera->projection ||
            projection > manifest.tolerances.camera)
            issue(result, "camera.alignment", "camera",
                  "Camera differs from authored/native reference; intentional profile offsets need an explicit "
                  "checkpoint camera");
        double maximum{};
        unsigned samples{};
        const auto sourceClip = clipFromWorld(*expectedCamera, float(manifest.width) / manifest.height),
                   observedClip = clipFromWorld(*frame.camera, float(manifest.width) / manifest.height);
        for (const auto &expected : truth)
            if (expected.position && expected.visible.value_or(true)) {
                const auto actual =
                    std::ranges::find(frame.presented, std::optional<ObjectId>(expected.id), &PresentedObject::source);
                if (actual == frame.presented.end())
                    continue;
                const auto a = projectToNdc(sourceClip, *expected.position),
                           b = projectToNdc(observedClip, actual->transform.position);
                if (a && b) {
                    ++samples;
                    maximum = std::max(maximum, std::hypot(double(a->x - b->x) * .5, double(a->y - b->y) * .5));
                }
            }
        metric(result, "position.normalized-viewport", samples ? std::optional<double>(maximum) : std::nullopt,
               "viewport fraction");
        metric(result, "position.screen-pixels",
               samples ? std::optional<double>(maximum * std::max(manifest.width, manifest.height)) : std::nullopt,
               "manifest viewport pixels",
               "normalized projection error scaled to the larger authored viewport dimension");
        if (samples && maximum > manifest.tolerances.normalizedPosition)
            issue(result, "camera.projected-position", "camera",
                  "Projected alignment exceeds normalized viewport threshold");
    } else {
        metric(result, "camera.position-error", std::nullopt, "world units");
        metric(result, "position.normalized-viewport", std::nullopt, "viewport fraction");
    }
    if (frame.decoded && frame.scene) {
        for (const auto &source : frame.decoded->objects)
            if (source.id) {
                const auto *binding = bindingFor(manifest, source);
                if (!binding)
                    continue;
                std::vector<const PresentedObject *> matches;
                for (const auto &object : frame.presented)
                    if (object.source == source.id && object.visible)
                        matches.push_back(&object);
                if (!source.visible) {
                    if (!matches.empty())
                        issue(result, "replacement.removed-source", "tracking",
                              "Presentation remains after native despawn", Severity::invalid,
                              std::to_string(*source.id));
                    continue;
                }
                if (binding->kind == "hide")
                    continue;
                if (matches.empty()) {
                    if (binding->required)
                        issue(result, "replacement.missing", "replacement", "Required configured replacement is absent",
                              Severity::invalid, std::to_string(*source.id));
                    continue;
                }
                for (const auto *object : matches) {
                    const auto warn = [&](std::string code, std::string message) {
                        issue(result, std::move(code), "replacement", std::move(message), Severity::invalid,
                              std::to_string(*source.id));
                        auto &i = result.issues.back();
                        i.rule = object->rule;
                        i.asset = object->asset;
                        i.alternatives = object->competing;
                        i.evidence = {"authored independent binding expectation",
                                      std::string("original type ") + std::to_string(unsigned(source.type))};
                    };
                    if (!binding->kind.empty() && object->kind != binding->kind)
                        warn("replacement.kind",
                             "Selected replacement kind conflicts with the authored object expectation");
                    if (!binding->asset.empty() && object->asset != binding->asset)
                        warn("replacement.asset", "Selected asset differs from the reviewed independent expectation");
                    if (!binding->rule.empty() && object->rule != binding->rule)
                        warn("replacement.rule", "A competing mapping rule won unexpectedly");
                    if (!binding->actor.empty() && object->actor != binding->actor)
                        warn("replacement.actor",
                             "Atlas actor differs from the reviewed source classification mapping");
                    if (binding->suppressOriginal && object->nativeParts && binding->kind != "material" &&
                        binding->kind != "native")
                        warn("replacement.suppression",
                             "Original geometry remains alongside the configured replacement");
                    if (binding->feet && source.actor) {
                        const auto error =
                            std::abs(object->transform.position.y - (source.actor->bounds.min.y + binding->offset.y));
                        metric(result, "grounding." + std::to_string(*source.id), error, "world units",
                               "current native actor bounds; no host collision simulation");
                        if (error > manifest.tolerances.position)
                            warn("replacement.grounding", "Sprite anchor does not follow native feet bounds");
                    }
                    if (object->directions > 1 && frame.camera) {
                        const auto angle =
                            viewAngle(*frame.camera, object->transform.position, source.transform.rotation.y);
                        if (angle) {
                            const auto previousBin =
                                previous ? std::ranges::find(previous->presented, source.id, &PresentedObject::source)
                                         : frame.presented.end();
                            const std::optional<unsigned> prior = previous && previousBin != previous->presented.end()
                                                                      ? std::optional<unsigned>(previousBin->direction)
                                                                      : std::nullopt;
                            const auto expected =
                                selectDirection(*angle, object->directions, object->directionHysteresis, prior);
                            if (expected != object->direction)
                                warn("animation.direction", "Observed direction is inconsistent with current "
                                                            "camera/facing and previous hysteresis bin");
                        }
                    }
                }
            }
    }
    unsigned missingBindings{};
    if (frame.decoded)
        for (const auto &binding : manifest.bindings)
            if (binding.required && std::ranges::none_of(frame.decoded->objects, [&](const auto &object) {
                    return (!binding.object || binding.object == object.id) &&
                           (!binding.type || binding.type == object.type);
                })) {
                ++missingBindings;
                issue(result, "replacement.source-missing", "identification",
                      "Required binding has no decoded source at this checkpoint; use an optional binding for an "
                      "intentionally absent/spawned-later source",
                      Severity::invalid,
                      binding.object ? std::to_string(*binding.object)
                                     : "type/" + std::to_string(unsigned(*binding.type)));
            }
    metric(result, "replacement.missing-binding-sources",
           frame.decoded ? std::optional<double>(missingBindings) : std::nullopt, "count",
           "authored required source bindings");
    if (reference) {
        if (!reference->referenceImage.empty()) {
            const auto &actual = reference->comparePresentation ? frame.reconstructed : frame.original;
            if (frame.referenceImage && actual) {
                const auto images = compareImages(*frame.referenceImage, *actual);
                metric(result, "image.reference-mean", images.meanAbsolute, "RGBA channel levels",
                       "explicit local RGBA8 reference", images.unavailable);
                metric(result, "image.changed-fraction", images.changedFraction, "fraction",
                       "explicit local RGBA8 reference", images.unavailable);
                if (!images.meanAbsolute)
                    issue(result, "image.reference-unavailable", "rendering", images.unavailable, Severity::blocking);
                else if (*images.meanAbsolute > manifest.tolerances.imageMean)
                    issue(result, "image.reference-error", "rendering",
                          "Image error exceeds the explicitly authored pixel tolerance");
            } else {
                metric(result, "image.reference-mean", {}, "RGBA channel levels", "explicit local RGBA8 reference",
                       "Required reference or captured output unavailable");
                issue(result, "image.reference-unavailable", "rendering",
                      "Required reference or captured output unavailable", Severity::blocking);
            }
        }
        if (reference->videoDigest && (!frame.snapshot || frame.snapshot->videoDigest != *reference->videoDigest))
            issue(result, "image.digest", "rendering",
                  "Native framebuffer digest differs from explicit checkpoint reference");
        if (reference->primitives && frame.sourcePrimitives != *reference->primitives)
            issue(result, "geometry.coverage", "extraction",
                  "Primitive count differs from the authored source reference");
        if (reference->minimumMeshes && frame.worldMeshes < *reference->minimumMeshes)
            issue(result, "geometry.missing-environment", "reconstruction",
                  "World mesh coverage is below the authored minimum");
    }
    if (previous && previous->decoded && frame.decoded) {
        for (const auto &object : frame.decoded->objects)
            if (object.id && object.visible) {
                const auto old = std::ranges::find(previous->decoded->objects, object.id, &ObjectState::id);
                if (old != previous->decoded->objects.end() && old->visible &&
                    distance(old->transform.position, object.transform.position) > manifest.tolerances.maxMovement)
                    issue(result, "mapping.transform-jump", "memory",
                          "Native decoded motion exceeds the authored continuity threshold; a transition may be "
                          "legitimate",
                          Severity::suspicious, std::to_string(*object.id));
            }
    }
    unsigned clockSamples{}, completedOneShots{}, resetChecks{};
    for (const auto &object : frame.presented)
        if (object.kind == "sprite" && object.animationSeconds) {
            ++clockSamples;
            if (!std::isfinite(*object.animationSeconds) || *object.animationSeconds < 0)
                issue(result, "animation.invalid-clock", "animation", "Presentation clock is nonfinite or negative");
            if (object.animationLoop == false && object.animationDuration &&
                *object.animationSeconds >= *object.animationDuration) {
                ++completedOneShots;
                if (object.animationFrame != object.animationTerminalFrame)
                    issue(result, "animation.one-shot-wrap", "animation",
                          "Completed nonlooping clip did not retain its terminal sample", Severity::invalid,
                          std::to_string(object.source.value_or(0)));
            }
            if (previous && previous->decoded && frame.decoded && object.source) {
                const auto old = std::ranges::find(previous->presented, object.source, &PresentedObject::source);
                const auto oldSource = std::ranges::find(previous->decoded->objects, object.source, &ObjectState::id),
                           source = std::ranges::find(frame.decoded->objects, object.source, &ObjectState::id);
                if (old != previous->presented.end() && old->animationSeconds &&
                    oldSource != previous->decoded->objects.end() && source != frame.decoded->objects.end() &&
                    (!source->animation || !source->animation->observedClock)) {
                    const bool changed = object.clip != old->clip || source->poseRevision != oldSource->poseRevision;
                    const auto dt =
                        std::max(0., frame.decoded->simulationSeconds - previous->decoded->simulationSeconds);
                    if (changed) {
                        ++resetChecks;
                        if (*object.animationSeconds > dt * 32 + manifest.tolerances.animationSeconds)
                            issue(result, "animation.missed-reset", "animation",
                                  "Clip/pose changed without resetting the presentation playback clock",
                                  Severity::invalid, std::to_string(*object.source));
                    } else if (*object.animationSeconds + manifest.tolerances.animationSeconds < *old->animationSeconds)
                        issue(result, "animation.unexpected-reset", "animation",
                              "Unchanged source pose/clip restarted its playback clock", Severity::invalid,
                              std::to_string(*object.source));
                }
            }
        }
    metric(result, "animation.observed-clocks", clockSamples ? std::optional<double>(clockSamples) : std::nullopt,
           "count", "actual sprite sampler playback metadata");
    metric(result, "animation.completed-one-shots",
           clockSamples ? std::optional<double>(completedOneShots) : std::nullopt);
    metric(result, "animation.pose-reset-checks", clockSamples ? std::optional<double>(resetChecks) : std::nullopt);
    for (auto &i : result.issues)
        i.frame = frame.backendFrame;
    return result;
}
ImageComparison compareImages(const RgbaImage &a, const RgbaImage &b, const Limits &limits) {
    ImageComparison result;
    const auto valid = [&](const auto &image) {
        return image.width && image.height && image.width <= 2048 && image.height <= 2048 &&
               std::uint64_t(image.width) * image.height * 4 == image.rgba.size() &&
               image.rgba.size() <= limits.imageBytes;
    };
    if (!valid(a) || !valid(b)) {
        result.unavailable = "Malformed/over-budget image";
        return result;
    }
    if (a.width != b.width || a.height != b.height) {
        result.unavailable = "Image dimensions differ; no implicit resizing for accuracy metrics";
        return result;
    }
    result.overlay = a;
    result.difference = a;
    result.sideBySide = {a.width * 2, a.height, std::vector<std::uint8_t>(a.rgba.size() * 2)};
    double total{}, maximum{};
    std::size_t changed{};
    for (unsigned y = 0; y < a.height; ++y)
        for (unsigned x = 0; x < a.width; ++x) {
            const auto p = (std::size_t(y) * a.width + x) * 4;
            bool different{};
            for (unsigned c = 0; c < 4; ++c) {
                const auto d = std::abs(int(a.rgba[p + c]) - int(b.rgba[p + c]));
                total += d;
                maximum = std::max(maximum, double(d));
                different |= d != 0;
                result.difference.rgba[p + c] = std::uint8_t(d);
                result.overlay.rgba[p + c] = std::uint8_t((unsigned(a.rgba[p + c]) + b.rgba[p + c]) / 2);
            }
            changed += different;
            result.difference.rgba[p] = std::max(result.difference.rgba[p], result.difference.rgba[p + 3]);
            result.difference.rgba[p + 3] = result.overlay.rgba[p + 3] = 255;
            const auto left = (std::size_t(y) * a.width * 2 + x) * 4, right = left + a.width * 4;
            std::copy_n(a.rgba.begin() + p, 4, result.sideBySide.rgba.begin() + left);
            std::copy_n(b.rgba.begin() + p, 4, result.sideBySide.rgba.begin() + right);
        }
    result.meanAbsolute = total / (std::size_t(a.width) * a.height * 4);
    result.maximum = maximum;
    result.changedFraction = double(changed) / (std::size_t(a.width) * a.height);
    return result;
}
Evaluation TrackingValidator::update(std::uint64_t frame, std::span<const PresentedObject> objects) {
    demand(objects.size() <= 1024 && (!last_ || frame > *last_),
           "Tracking validation requires bounded increasing frames");
    Evaluation result;
    unsigned switches{}, duplicates{}, lost{}, reacquired{}, ambiguous{};
    std::set<ObjectId> seen;
    std::map<std::uint64_t, ObjectId> owners;
    for (const auto &o : objects)
        if (o.source && o.visible) {
            if (!seen.insert(*o.source).second) {
                ++duplicates;
                continue;
            }
            if (o.ambiguous || !o.track) {
                ++ambiguous;
                continue;
            }
            const auto owner = owners.find(o.track);
            if (owner != owners.end() && owner->second != *o.source) {
                ++duplicates;
                issue(result, "tracking.merge", "tracking", "Two verified sources share one tracked identity");
            }
            owners[o.track] = *o.source;
            auto &known = identities_[*o.source];
            if (known.track) {
                if (known.track != o.track) {
                    ++switches;
                    issue(result, "tracking.identity-switch", "tracking", "Verified source changed tracked identity");
                }
                if (!known.visible)
                    ++reacquired;
            } else
                known.first = frame;
            known.track = o.track;
            known.last = frame;
            known.visible = true;
        }
    for (auto &[id, known] : identities_)
        if (known.visible && !seen.contains(id)) {
            known.visible = false;
            ++lost;
        }
    demand(identities_.size() <= 4096, "Tracked history budget exceeded");
    metric(result, "tracking.identity-switches", switches);
    metric(result, "tracking.duplicates-merges", duplicates);
    metric(result, "tracking.lost", lost);
    metric(result, "tracking.reacquired", reacquired);
    metric(result, "tracking.ambiguous", ambiguous);
    double lifetime{};
    for (const auto &[id, known] : identities_) {
        static_cast<void>(id);
        lifetime = std::max(lifetime, double(known.last - known.first + 1));
    }
    metric(result, "tracking.maximum-duration", lifetime, "frames");
    last_ = frame;
    return result;
}
Distribution distribution(std::span<const double> values) {
    Distribution out;
    if (values.empty())
        return out;
    demand(values.size() <= 65536, "Timing sample budget exceeded");
    std::vector<double> sorted(values.begin(), values.end());
    for (double v : sorted)
        demand(std::isfinite(v) && v >= 0, "Invalid timing sample");
    std::ranges::sort(sorted);
    const auto percentile = [&](double p) {
        return sorted[std::min(sorted.size() - 1, std::size_t(std::ceil(p * sorted.size())) - 1)];
    };
    out.samples = unsigned(sorted.size());
    out.median = percentile(.5);
    out.p95 = percentile(.95);
    out.p99 = percentile(.99);
    return out;
}
} // namespace mrr::compatibility
