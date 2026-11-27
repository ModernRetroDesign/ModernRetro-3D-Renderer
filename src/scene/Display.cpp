// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/DisplayJson.hpp>
#include <nlohmann/json.hpp>
#include <cmath>
#include <stdexcept>
#include <set>
namespace mrr {
DisplaySettings displayPreset(CrtPreset p) {
    DisplaySettings s;s.enabled=true;s.preset=p;
    switch(p) {
    case CrtPreset::clean:s.scanlines=.18F;s.mask=.08F;break;
    case CrtPreset::consumer:s.scanlines=.45F;s.mask=.2F;s.curvature=.12F;s.glow=.12F;s.softness=.35F;s.bleed=.25F;s.vignette=.2F;s.brightness=1.12F;break;
    case CrtPreset::arcade:s.scanlines=.65F;s.mask=.3F;s.glow=.1F;s.curvature=.06F;s.brightness=1.18F;break;
    case CrtPreset::professional:s.scanlines=.4F;s.mask=.12F;s.pattern=CrtMask::aperture;s.brightness=1.08F;break;
    case CrtPreset::subtle:s.scanlines=.15F;s.vignette=.08F;s.softness=.12F;break;
    case CrtPreset::custom:break;
    default:throw std::invalid_argument("Unknown CRT preset");
    }return s;
}
void validateDisplay(const DisplaySettings &s) {
    if(unsigned(s.preset)>5 || unsigned(s.policy)>2 || unsigned(s.pattern)>1)
        throw std::invalid_argument("Invalid display enum");
    for(float v:{s.scanlines,s.mask,s.curvature,s.glow,s.softness,s.bleed,s.vignette,s.convergence})
        if(!std::isfinite(v)||v<0||v>1)throw std::invalid_argument("Display strength must be finite and between zero and one");
    if(!std::isfinite(s.brightness)||s.brightness<.5F||s.brightness>1.6F)
        throw std::invalid_argument("Display brightness outside safe numeric bounds");
}
bool activeDisplay(const DisplaySettings &s) noexcept {
    return s.enabled && (s.scanlines!=0||s.mask!=0||s.curvature!=0||s.glow!=0||s.softness!=0||
        s.bleed!=0||s.vignette!=0||s.convergence!=0||s.brightness!=1||s.interlaced);
}
void to_json(nlohmann::json &j,const DisplaySettings &s) {
    validateDisplay(s);
    j={{"enabled",s.enabled},{"reducedFlicker",s.reducedFlicker},{"logicalScanlines",s.logicalScanlines},
       {"interlaced",s.interlaced},{"preset",s.preset},{"policy",s.policy},{"pattern",s.pattern},
       {"scanlines",s.scanlines},{"mask",s.mask},{"curvature",s.curvature},{"glow",s.glow},
       {"softness",s.softness},{"bleed",s.bleed},{"vignette",s.vignette},
       {"convergence",s.convergence},{"brightness",s.brightness}};
}
void from_json(const nlohmann::json &j,DisplaySettings &s) {
    DisplaySettings v;
    if(!j.is_object()||j.size()>16)throw std::invalid_argument("Display settings object bound");
    nlohmann::json defaults=v;
    for(auto it=j.begin();it!=j.end();++it)if(!defaults.contains(it.key()))throw std::invalid_argument("Unknown display setting");
    for(auto key:{"enabled","reducedFlicker","logicalScanlines","interlaced"})
        if(j.contains(key)&&!j.at(key).is_boolean())throw std::invalid_argument("Display boolean type");
    for(auto [key,max]:{std::pair{"preset",5},std::pair{"policy",2},std::pair{"pattern",1}})
        if(j.contains(key)&&(!j.at(key).is_number_integer()||j.at(key).get<double>()<0||j.at(key).get<double>()>max))
            throw std::invalid_argument("Display enum type or range");
#define MRR_DISPLAY_READ(member) if(j.contains(#member))v.member=j.at(#member).get<decltype(v.member)>();
    MRR_DISPLAY_READ(enabled) MRR_DISPLAY_READ(reducedFlicker) MRR_DISPLAY_READ(logicalScanlines)
    MRR_DISPLAY_READ(interlaced) MRR_DISPLAY_READ(preset) MRR_DISPLAY_READ(policy) MRR_DISPLAY_READ(pattern)
    MRR_DISPLAY_READ(scanlines) MRR_DISPLAY_READ(mask) MRR_DISPLAY_READ(curvature) MRR_DISPLAY_READ(glow)
    MRR_DISPLAY_READ(softness) MRR_DISPLAY_READ(bleed) MRR_DISPLAY_READ(vignette)
    MRR_DISPLAY_READ(convergence) MRR_DISPLAY_READ(brightness)
#undef MRR_DISPLAY_READ
    validateDisplay(v);s=v;
}
DisplaySettings parseDisplay(std::string_view input) {
    if(input.size()>8192)throw std::invalid_argument("Display document byte budget");
    unsigned nodes{};std::set<std::string> keys;
    auto j=nlohmann::json::parse(input,[&](int depth,nlohmann::json::parse_event_t event,nlohmann::json &value){
        if(depth>1||++nodes>80)throw std::invalid_argument("Display document structure bound");
        if(event==nlohmann::json::parse_event_t::key&&!keys.insert(value.get<std::string>()).second)
            throw std::invalid_argument("Duplicate display setting");return true;});
    return j.get<DisplaySettings>();
}
} // namespace mrr
