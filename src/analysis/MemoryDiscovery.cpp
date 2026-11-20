#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace mrr::analysis {
namespace {
[[noreturn]] void fail(std::string_view reason) {
    throw std::runtime_error(std::string(reason));
}
RegionIdentity identity(const MemoryRegion &r) {
    return {std::string(r.id), r.base, r.size, r.bankSize, r.selectedBank, r.view, r.addressSpace};
}
const RegionImage &image(const Snapshot &s, std::string_view region, std::optional<unsigned> bank) {
    const auto i = std::ranges::find_if(
        s.regions, [&](const auto &r) { return r.identity.id == region && (!bank || *bank == r.identity.bank); });
    if (i == s.regions.end())
        fail("Snapshot region/bank missing");
    return *i;
}
bool compatible(const Snapshot &a, const Snapshot &b, const SearchSpec &spec) {
    return a.context == b.context &&
           image(a, spec.region, spec.bank).identity == image(b, spec.region, spec.bank).identity;
}
void validateQuery(const Encoding &encoding, const Query &query) {
    if (!std::isfinite(query.tolerance) || query.tolerance < 0 ||
        unsigned(query.predicate) > unsigned(Predicate::baselineDifferent))
        fail("Invalid query predicate/tolerance");
    if (query.predicate == Predicate::equal || query.predicate == Predicate::notEqual ||
        query.predicate == Predicate::range || query.predicate == Predicate::increasedBy ||
        query.predicate == Predicate::decreasedBy) {
        if ((encoding.kind == ValueKind::bytes) != std::holds_alternative<std::vector<std::byte>>(query.value))
            fail("Query type differs from scalar encoding");
        compare(query.value, query.value, query.tolerance);
    }
    if (query.predicate == Predicate::range && compare(query.value, query.upper, query.tolerance) > 0)
        fail("Query range is reversed");
}
bool matches(const Value &current, const std::optional<Value> &previous, const std::optional<Value> &baseline,
             const Query &q) {
    const auto cmp = [&](const Value &a, const Value &b) { return compare(a, b, q.tolerance); };
    switch (q.predicate) {
    case Predicate::any:
        return true;
    case Predicate::equal:
        return cmp(current, q.value) == 0;
    case Predicate::notEqual:
        return cmp(current, q.value) != 0;
    case Predicate::range:
        return cmp(current, q.value) >= 0 && cmp(current, q.upper) <= 0;
    case Predicate::baselineEqual:
        return baseline && cmp(current, *baseline) == 0;
    case Predicate::baselineDifferent:
        return baseline && cmp(current, *baseline) != 0;
    default:
        break;
    }
    if (!previous)
        return false;
    const auto difference = cmp(current, *previous);
    if (q.predicate == Predicate::changed)
        return difference != 0;
    if (q.predicate == Predicate::unchanged)
        return difference == 0;
    if (q.predicate == Predicate::increased)
        return difference > 0;
    if (q.predicate == Predicate::decreased)
        return difference < 0;
    const bool increase = q.predicate == Predicate::increasedBy;
    if ((increase && difference < 0) || (!increase && difference > 0))
        return false;
    // Exact integer differences, including UINT64_MAX, avoid floating conversion.
    if (const auto *c = std::get_if<std::uint64_t>(&current)) {
        if (const auto *p = std::get_if<std::uint64_t>(&*previous)) {
            const auto delta = increase ? *c - *p : *p - *c;
            return cmp(Value{delta}, q.value) == 0;
        }
    }
    if (const auto *c = std::get_if<std::int64_t>(&current)) {
        if (const auto *p = std::get_if<std::int64_t>(&*previous)) {
            const auto delta = increase ? std::uint64_t(*c) - std::uint64_t(*p) : std::uint64_t(*p) - std::uint64_t(*c);
            return cmp(Value{delta}, q.value) == 0;
        }
    }
    const auto c = number(current), p = number(*previous), v = number(q.value);
    return c && p && v && std::abs((increase ? *c - *p : *p - *c) - *v) <= q.tolerance;
}
} // namespace
std::string_view reviewName(Review value) {
    static constexpr std::array names{"Observed", "Candidate",  "Inferred", "User verified", "Automatically validated",
                                      "Rejected", "Unsupported"};
    return names.at(static_cast<unsigned>(value));
}
void validate(const Encoding &e) {
    if ((e.kind == ValueKind::bytes &&
         (e.scale != 1 || e.bias != 0 || e.mask != UINT64_MAX || e.shift || e.fractionalBits || e.signedStorage)) ||
        (e.kind == ValueKind::floating && (e.mask != UINT64_MAX || e.shift || e.fractionalBits || e.signedStorage)))
        fail("Encoding option is not applicable to bytes/float storage");
    if (e.width < 1 || e.width > (e.kind == ValueKind::bytes ? 64U : 8U) || e.fractionalBits >= 64 || e.shift >= 64 ||
        !std::isfinite(e.scale) || !std::isfinite(e.bias) || e.scale == 0 ||
        (e.kind == ValueKind::floating && e.width != 4 && e.width != 8) ||
        (e.kind != ValueKind::bytes && e.shift >= e.width * 8) ||
        (e.kind == ValueKind::fixed && e.fractionalBits >= e.width * 8))
        fail("Invalid scalar encoding");
}
std::optional<Value> interpret(std::span<const std::byte> bytes, const Encoding &e) {
    validate(e);
    if (bytes.size() < e.width)
        return {};
    if (e.kind == ValueKind::bytes)
        return Value{std::vector<std::byte>(bytes.begin(), bytes.begin() + e.width)};
    std::uint64_t raw{};
    for (unsigned i = 0; i < e.width; ++i) {
        const auto index = e.order == ByteOrder::little ? i : e.width - i - 1;
        raw |= std::uint64_t(std::to_integer<unsigned>(bytes[index])) << (i * 8);
    }
    if (e.kind == ValueKind::floating) {
        const double v = e.width == 4 ? double(std::bit_cast<float>(std::uint32_t(raw))) : std::bit_cast<double>(raw);
        const auto result = v * e.scale + e.bias;
        if (!std::isfinite(result))
            return {};
        return Value{result};
    }
    raw = (raw & e.mask) >> e.shift;
    if (e.kind == ValueKind::boolean)
        raw = raw ? 1 : 0;
    const bool isSigned = e.kind == ValueKind::signedInteger || (e.kind == ValueKind::fixed && e.signedStorage);
    auto extended = raw;
    if (isSigned && e.width < 8 && (raw & (std::uint64_t(1) << (e.width * 8 - 1))))
        extended |= (~std::uint64_t{}) << (e.width * 8);
    const auto signedValue = std::bit_cast<std::int64_t>(extended);
    if (e.kind != ValueKind::fixed && e.scale == 1 && e.bias == 0)
        return isSigned ? Value{signedValue} : Value{raw};
    const double v = (isSigned ? double(signedValue) : double(raw)) *
                         std::ldexp(1.0, e.kind == ValueKind::fixed ? -int(e.fractionalBits) : 0) * e.scale +
                     e.bias;
    if (!std::isfinite(v))
        return {};
    return Value{v};
}
Value parseValue(std::string_view text, const Encoding &e) {
    validate(e);
    if (e.kind == ValueKind::bytes) {
        if (text.empty() || text.size() % 2 || text.size() != e.width * 2)
            fail("Byte query requires exact hex width");
        std::vector<std::byte> out;
        for (std::size_t i = 0; i < text.size(); i += 2) {
            unsigned x{};
            const auto [p, ec] = std::from_chars(text.data() + i, text.data() + i + 2, x, 16);
            if (ec != std::errc{} || p != text.data() + i + 2)
                fail("Invalid byte query");
            out.push_back(std::byte(x));
        }
        return out;
    }
    if (e.kind == ValueKind::fixed || e.kind == ValueKind::floating || e.scale != 1 || e.bias != 0) {
        double v{};
        const auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
        if (ec != std::errc{} || p != text.data() + text.size() || !std::isfinite(v))
            fail("Invalid numeric query");
        return v;
    }
    if (e.kind == ValueKind::signedInteger) {
        std::int64_t v{};
        const auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
        if (ec != std::errc{} || p != text.data() + text.size())
            fail("Invalid signed query");
        return v;
    }
    std::uint64_t v{};
    const auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (ec != std::errc{} || p != text.data() + text.size())
        fail("Invalid unsigned query");
    return v;
}
std::optional<double> number(const Value &value) {
    return std::visit(
        [](const auto &v) -> std::optional<double> {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_arithmetic_v<T>)
                return double(v);
            else
                return {};
        },
        value);
}
std::string valueText(const Value &value) {
    std::ostringstream out;
    out << std::setprecision(17);
    std::visit(
        [&](const auto &v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_arithmetic_v<T>)
                out << v;
            else
                for (auto b : v)
                    out << std::hex << std::setw(2) << std::setfill('0') << std::to_integer<unsigned>(b);
        },
        value);
    return out.str();
}
int compare(const Value &a, const Value &b, double tolerance) {
    if (!std::isfinite(tolerance) || tolerance < 0)
        fail("Invalid comparison tolerance");
    return std::visit(
        [&](const auto &x, const auto &y) -> int {
            using X = std::decay_t<decltype(x)>;
            using Y = std::decay_t<decltype(y)>;
            if constexpr (std::is_integral_v<X> && std::is_integral_v<Y>)
                return std::cmp_less(x, y) ? -1 : std::cmp_greater(x, y) ? 1 : 0;
            else if constexpr (std::is_arithmetic_v<X> && std::is_arithmetic_v<Y>) {
                const auto delta = double(x) - double(y);
                if (!std::isfinite(delta))
                    fail("Nonfinite comparison");
                return std::abs(delta) <= tolerance ? 0 : delta < 0 ? -1 : 1;
            } else if constexpr (std::is_same_v<X, Y>)
                return x < y ? -1 : x > y ? 1 : 0;
            else
                fail("Incompatible query value type");
        },
        a, b);
}
std::span<const std::byte> Snapshot::view(std::string_view region, std::uint64_t at, std::size_t size,
                                          std::optional<unsigned> bank) const {
    const RegionImage *match = nullptr;
    for (const auto &r : regions)
        if (r.identity.id == region && (!bank || *bank == r.identity.bank) && at >= r.offset &&
            at - r.offset <= r.bytes.size() && size <= r.bytes.size() - std::size_t(at - r.offset)) {
            if (match)
                fail("Ambiguous snapshot read; qualify bank/view or capture distinct windows");
            match = &r;
        }
    if (match)
        return std::span(match->bytes).subspan(std::size_t(at - match->offset), size);
    fail("Read exceeds captured region/bank window");
}
std::size_t Snapshot::byteSize() const {
    std::size_t sum{};
    for (const auto &r : regions)
        sum += r.bytes.size();
    return sum;
}
std::uint64_t contentDigest(std::span<const std::byte> bytes) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (auto b : bytes)
        hash = (hash ^ std::to_integer<unsigned>(b)) * 1099511628211ULL;
    return hash;
}
Snapshot capture(const IEmulatorBackend &core, Context context, std::span<const Selection> selections,
                 const Limits &limits) {
    if (selections.empty() || selections.size() > 64 || limits.snapshotBytes > 64 * 1024 * 1024)
        fail("Snapshot selection/budget exceeds limit");
    const auto number = core.frameNumber();
    const auto *frame = std::get_if<std::uint64_t>(&number);
    const auto descriptors = core.memoryRegions();
    const auto *regions = std::get_if<std::span<const MemoryRegion>>(&descriptors);
    if (!frame || !regions || context.console != core.systemInformation().systemId)
        fail("Emulator snapshot capability/context unavailable");
    if (const auto *cartridge = dynamic_cast<const ICartridgeBackend *>(&core);
        cartridge && cartridge->cartridge() && context.romHash != cartridge->cartridge()->sha256)
        fail("Snapshot ROM identity differs");
    Snapshot out;
    out.context = std::move(context);
    out.frame = *frame;
    std::size_t bytes{};
    for (const auto &selection : selections) {
        const auto r = std::ranges::find(*regions, selection.region, &MemoryRegion::id);
        if (r == regions->end() || !selection.size || selection.offset > r->size ||
            selection.size > r->size - selection.offset || selection.size > limits.snapshotBytes - bytes ||
            (selection.bank && *selection.bank != r->selectedBank))
            fail("Invalid or unavailable snapshot range/bank");
        for (const auto &previous : out.regions)
            if (previous.identity.id == selection.region &&
                selection.offset < previous.offset + previous.bytes.size() &&
                previous.offset < selection.offset + selection.size)
                fail("Overlapping snapshot selections");
        RegionImage copy{identity(*r), selection.offset, std::vector<std::byte>(std::size_t(selection.size))};
        if (!std::holds_alternative<std::monostate>(core.readMemory(selection.region, selection.offset, copy.bytes)))
            fail("Region cannot be safely inspected at this frame");
        bytes += copy.bytes.size();
        out.regions.push_back(std::move(copy));
    }
    const auto video = core.videoFrame();
    if (const auto *pixels = std::get_if<VideoFrame>(&video))
        out.videoDigest = contentDigest(pixels->rgba8);
    const auto after = core.frameNumber();
    const auto afterRegions = core.memoryRegions();
    if (after != number || !std::holds_alternative<std::span<const MemoryRegion>>(afterRegions))
        fail("Frame changed while taking snapshot");
    for (const auto &copy : out.regions) {
        const auto list = std::get<std::span<const MemoryRegion>>(afterRegions);
        const auto r = std::ranges::find(list, copy.identity.id, &MemoryRegion::id);
        if (r == list.end() || identity(*r) != copy.identity)
            fail("Mapping changed during snapshot");
    }
    return out;
}
void MemorySearch::begin(std::shared_ptr<const Snapshot> snapshot, SearchSpec spec, Query query) {
    validate(spec.encoding);
    validateQuery(spec.encoding, query);
    if (!snapshot || limits_.snapshotBytes > 64 * 1024 * 1024 || snapshot->byteSize() > limits_.snapshotBytes ||
        limits_.historyBytes > 256 * 1024 * 1024 || snapshot->byteSize() > limits_.historyBytes || !limits_.history ||
        limits_.history > 64 || !limits_.candidates || limits_.candidates > 4'194'304 || !spec.alignment ||
        spec.alignment > 4096 || spec.size < spec.encoding.width)
        fail("Invalid search configuration");
    snapshot->view(spec.region, spec.offset, std::size_t(spec.size), spec.bank);
    if (spec.offset > std::numeric_limits<std::uint64_t>::max() - spec.size)
        fail("Search range overflow");
    if (query.predicate != Predicate::any && query.predicate != Predicate::equal &&
        query.predicate != Predicate::notEqual && query.predicate != Predicate::range)
        fail("Initial query requires a value or unknown scan");
    spec_ = std::move(spec);
    query_ = std::move(query);
    baseline_ = previous_ = incoming_ = std::move(snapshot);
    history_.clear();
    offsets_.clear();
    work_.clear();
    cursor_ = spec_.offset;
    const auto remainder = cursor_ % spec_.alignment;
    if (remainder)
        cursor_ += spec_.alignment - remainder;
    end_ = spec_.offset + spec_.size - spec_.encoding.width;
    running_ = initial_ = true;
    truncated_ = false;
    milliseconds_ = 0;
}
void MemorySearch::refine(std::shared_ptr<const Snapshot> snapshot, Query query) {
    validateQuery(spec_.encoding, query);
    if (running_ || !previous_ || !snapshot || snapshot->byteSize() > limits_.historyBytes ||
        snapshot->byteSize() > limits_.snapshotBytes || !compatible(*previous_, *snapshot, spec_) ||
        snapshot->frame <= previous_->frame)
        fail("Refine requires a later compatible snapshot and completed scan");
    snapshot->view(spec_.region, spec_.offset, std::size_t(spec_.size), spec_.bank);
    incoming_ = std::move(snapshot);
    query_ = std::move(query);
    work_.clear();
    index_ = 0;
    initial_ = false;
    running_ = true;
}
bool MemorySearch::advance(unsigned operations) {
    if (!running_)
        return true;
    if (!operations || operations > 65536)
        fail("Invalid incremental work budget");
    const auto start = std::chrono::steady_clock::now();
    try {
        for (unsigned n = 0; n < operations && running_; ++n) {
            const bool done = initial_ ? cursor_ > end_ : index_ >= offsets_.size();
            if (done) {
                offsets_.swap(work_);
                work_.clear();
                previous_ = incoming_;
                history_.push_back(previous_);
                std::size_t bytes{};
                for (const auto &h : history_)
                    bytes += h->byteSize();
                while (history_.size() > limits_.history || (bytes > limits_.historyBytes && history_.size() > 1)) {
                    bytes -= history_.front()->byteSize();
                    history_.pop_front();
                }
                running_ = false;
                break;
            }
            const auto at = initial_ ? cursor_ : offsets_[index_++];
            if (initial_) {
                if (end_ - cursor_ < spec_.alignment)
                    cursor_ = end_ + 1;
                else
                    cursor_ += spec_.alignment;
            }
            const auto current =
                interpret(incoming_->view(spec_.region, at, spec_.encoding.width, spec_.bank), spec_.encoding);
            if (!current)
                continue;
            std::optional<Value> previous, baseline;
            if (!initial_) {
                previous =
                    interpret(previous_->view(spec_.region, at, spec_.encoding.width, spec_.bank), spec_.encoding);
                baseline =
                    interpret(baseline_->view(spec_.region, at, spec_.encoding.width, spec_.bank), spec_.encoding);
            }
            if (matches(*current, previous, baseline, query_)) {
                if (work_.size() < limits_.candidates)
                    work_.push_back(at);
                else
                    truncated_ = true;
            }
        }
    } catch (...) {
        cancel();
        throw;
    }
    milliseconds_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return !running_;
}
void MemorySearch::cancel() {
    running_ = false;
    work_.clear();
    incoming_ = previous_;
}
double MemorySearch::progress() const {
    if (!running_)
        return 1;
    if (initial_)
        return std::clamp(double(cursor_ - spec_.offset) / double(spec_.size), 0.0, 1.0);
    return offsets_.empty() ? 1 : double(index_) / double(offsets_.size());
}
Candidate MemorySearch::candidate(std::size_t index) const {
    if (running_ || index >= offsets_.size())
        fail("Search result unavailable");
    Candidate out;
    out.context = previous_->context;
    out.region = image(*previous_, spec_.region, spec_.bank).identity;
    out.offset = offsets_[index];
    out.encoding = spec_.encoding;
    for (const auto &snapshot : history_)
        if (const auto value =
                interpret(snapshot->view(spec_.region, out.offset, spec_.encoding.width, spec_.bank), spec_.encoding))
            out.history.push_back({snapshot->frame, *value});
    if (truncated_)
        out.contradictions.push_back("Search candidate limit reached; results are incomplete");
    return out;
}
} // namespace mrr::analysis
