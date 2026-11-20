#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include "AnalysisJson.hpp"
#include <charconv>

namespace mrr::analysis {
using namespace detail;
namespace {
std::uint64_t hexAddress(std::string_view value) {
    demand(value.starts_with("0x") && value.size() > 2 && value.size() <= 18, "Invalid Studio hexadecimal address");
    std::uint64_t result{};
    const auto [p, ec] = std::from_chars(value.data() + 2, value.data() + value.size(), result, 16);
    demand(ec == std::errc{} && p == value.data() + value.size(), "Invalid Studio hexadecimal address");
    return result;
}
bool consoleMatches(std::string_view studio, std::string_view renderer) {
    if (studio == renderer)
        return true;
    if (studio == "nes")
        return renderer == "nes-ntsc" || renderer == "nes-pal" || renderer == "famicom";
    if (studio == "gb")
        return renderer == "gameboy";
    if (studio == "gbc")
        return renderer == "gameboy-color";
    if (studio == "sms")
        return renderer == "master-system" || renderer == "mark-iii";
    return false;
}
Encoding studioEncoding(const Json &symbol) {
    Encoding encoding;
    const auto type = text(symbol, "dataType", 32);
    if (type == "fixedPoint") {
        const auto &fixed = symbol.at("fixedPoint");
        fields(fixed, {"storageBits", "fractionalBits", "signed"});
        const auto bits = unsignedValue(fixed.at("storageBits"));
        demand(bits == 8 || bits == 16 || bits == 32, "Unsupported Studio fixed storage");
        encoding.kind = ValueKind::fixed;
        encoding.width = unsigned(bits / 8);
        encoding.fractionalBits = u32(fixed.at("fractionalBits"));
        encoding.signedStorage = fixed.at("signed").get<bool>();
    } else {
        const bool signedType = type.starts_with("int");
        const bool unsignedType = type.starts_with("uint");
        demand(signedType || unsignedType, "Unsupported Studio scalar type");
        const auto bits = type.substr(signedType ? 3 : 4);
        unsigned count{};
        const auto [p, ec] = std::from_chars(bits.data(), bits.data() + bits.size(), count);
        demand(ec == std::errc{} && p == bits.data() + bits.size() && (count == 8 || count == 16 || count == 32),
               "Unsupported Studio integer width");
        encoding.width = count / 8;
        encoding.kind = signedType ? ValueKind::signedInteger : ValueKind::unsignedInteger;
    }
    const auto order = text(symbol, "endianness", 16);
    demand(order == "little" || order == "big", "Unsupported Studio byte order");
    encoding.order = order == "little" ? ByteOrder::little : ByteOrder::big;
    if (symbol.contains("scale"))
        encoding.scale = symbol.at("scale").get<double>();
    if (symbol.contains("bitMask"))
        encoding.mask = hexAddress(text(symbol, "bitMask", 18));
    validate(encoding);
    return encoding;
}
} // namespace
StudioImport importStudio(std::string_view document, std::span<const DomainMapping> mappings, Context contextValue) {
    const auto j = parseJson(document, 4 * 1024 * 1024);
    fields(j, {"schemaVersion", "game", "source", "symbols"});
    const auto version = text(j, "schemaVersion", 8);
    demand(version == "1.0" || version == "1.1" || version == "1.2", "Unsupported Studio schema version");
    const auto &game = j.at("game");
    fields(game, {"title", "system", "romSha256", "synthetic"});
    const auto &source = j.at("source");
    fields(source, {"sessionId", "emulator"});
    const auto &emulator = source.at("emulator");
    fields(emulator, {"adapterId", "name", "version"});
    StudioImport result;
    result.originalJson = std::string(document);
    result.sessionId = text(source, "sessionId", 64);
    result.system = text(game, "system", 32);
    result.romHash = text(game, "romSha256", 64);
    result.synthetic = game.at("synthetic").get<bool>();
    demand(result.romHash.size() == 64 && std::ranges::all_of(result.romHash,
                                                              [](unsigned char c) {
                                                                  return (c >= '0' && c <= '9') ||
                                                                         (c >= 'a' && c <= 'f') ||
                                                                         (c >= 'A' && c <= 'F');
                                                              }),
           "Invalid Studio ROM hash");
    std::transform(result.romHash.begin(), result.romHash.end(), result.romHash.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    demand(j.at("symbols").is_object() && j.at("symbols").size() <= 4096 && mappings.size() <= 64,
           "Studio import exceeds count limit");
    if (!consoleMatches(result.system, contextValue.console) || result.romHash != contextValue.romHash) {
        result.issues.push_back("ROM/system mismatch: symbols are preserved but not bound");
        return result;
    }
    for (const auto &[name, symbol] : j.at("symbols").items()) {
        demand(name.size() <= 128, "Studio symbol name too long");
        try {
            const auto domain = text(symbol, "domain");
            const auto address = hexAddress(text(symbol, "address", 18));
            const auto space = text(symbol, "addressSpace", 32);
            const auto mapping = std::ranges::find(mappings, domain, &DomainMapping::external);
            demand(mapping != mappings.end(), "No explicit domain-to-region mapping");
            demand(space == "domainOffset", "Studio CPU/physical namespaces require a separately verified mapping");
            for (const auto *feature : {"pointerPath", "conditions", "array", "coordinateTransform"})
                demand(!symbol.contains(feature),
                       "Structured/conditional Studio mapping retained for review; not silently converted to a scalar");
            const auto encoding = studioEncoding(symbol);
            demand(mapping->size && address >= mapping->externalBase &&
                       address - mapping->externalBase <= mapping->size &&
                       encoding.width <= mapping->size - (address - mapping->externalBase) &&
                       mapping->regionOffset <= UINT64_MAX - mapping->size,
                   "Studio scalar exceeds mapped domain range");
            if (symbol.contains("bank"))
                demand(mapping->bank && text(symbol, "bank", 128) == mapping->externalBank,
                       "Studio bank does not match explicit renderer mapping");
            Candidate candidate;
            candidate.context = contextValue;
            candidate.offset = mapping->regionOffset + address - mapping->externalBase;
            candidate.region = {mapping->region,
                                0,
                                mapping->regionOffset + mapping->size,
                                mapping->size,
                                mapping->bank.value_or(0),
                                MemoryView::physical,
                                MemoryAddressSpace::unspecified};
            candidate.encoding = encoding;
            candidate.meaning = name;
            const auto status = text(symbol, "validationStatus", 32);
            demand(status == "candidate" || status == "reviewed" || status == "verified" || status == "rejected",
                   "Invalid Studio review state");
            candidate.review = result.synthetic       ? Review::unsupported
                               : status == "rejected" ? Review::rejected
                                                      : Review::inferred;
            candidate.notes = "Imported " + status + " claim from " + text(emulator, "adapterId") + " " +
                              text(emulator, "version") + "; renderer verification still required";
            candidate.evidence.push_back("Source session " + result.sessionId + "; domain " + domain +
                                         "; explicit region mapping " + mapping->region);
            if (symbol.contains("confidenceScore")) {
                candidate.score = symbol.at("confidenceScore").get<double>();
                demand(std::isfinite(candidate.score) && candidate.score >= 0 && candidate.score <= 1,
                       "Invalid Studio heuristic score");
            }
            if (symbol.contains("evidence")) {
                const auto &evidence = symbol.at("evidence");
                demand(evidence.is_array() && evidence.size() <= 32, "Studio evidence limit exceeded");
                for (const auto &entry : evidence) {
                    const auto origin = entry.contains("sessionId") ? text(entry, "sessionId", 64) : result.sessionId;
                    const auto detailValue = text(entry, "detail", 512);
                    const auto &captures = entry.at("captureSequences");
                    demand(captures.is_array() && captures.size() <= 256, "Studio evidence capture limit exceeded");
                    std::string frames;
                    for (const auto &capture : captures) {
                        if (!frames.empty())
                            frames += ",";
                        frames += std::to_string(unsignedValue(capture));
                    }
                    candidate.evidence.push_back("Origin " + origin + " captures " + frames + ": " + detailValue);
                }
            }
            if (result.synthetic)
                candidate.contradictions.push_back(
                    "Synthetic Studio fixture; not evidence of an emulated game mapping");
            candidate.contradictions.push_back(
                "External review claims are preserved, not promoted to renderer verification");
            result.candidates.push_back(std::move(candidate));
        } catch (const std::exception &error) {
            result.issues.push_back(name + ": " + error.what());
        }
    }
    return result;
}
std::string exportStudio(const StudioImport &value) {
    parseJson(value.originalJson, 4 * 1024 * 1024);
    return value.originalJson;
}
} // namespace mrr::analysis
