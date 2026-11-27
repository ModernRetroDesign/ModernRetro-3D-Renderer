// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Character.hpp>
#include "../analysis/AnalysisJson.hpp"
namespace mrr::character {
Settings parseSettings(std::string_view text) {
    using namespace analysis::detail;
    const auto j=parseJson(text);fields(j,{"rig","fallback","states","root","reviewedInference","retargetSource","retarget","attachments"});
    Settings s;s.rig=j.value("rig",std::string{});s.fallback=j.value("fallback",std::string("idle"));s.reviewedInference=j.value("reviewedInference",false);
    demand(!s.rig.empty()&&s.rig.size()<=128&&s.fallback.size()<=128,"Invalid character rig/fallback");
    if(j.contains("root")){const auto &r=j.at("root");fields(r,{"maximumTranslation","rotation"});
        s.root.maximumTranslation=r.value("maximumTranslation",0.F);s.root.rotation=r.value("rotation",true);
        demand(std::isfinite(s.root.maximumTranslation)&&s.root.maximumTranslation>=0&&s.root.maximumTranslation<=2,"Root offset exceeds local presentation limit");}
    if(j.contains("states")){demand(j.at("states").is_object()&&j.at("states").size()<=64,"Character state budget exceeded");
        for(auto it=j.at("states").begin();it!=j.at("states").end();++it){const auto &v=it.value();fields(v,{"clip","rate","offset","fade","loop","priority"});PlaybackRequest r;
            r.clip=v.at("clip").get<std::string>();r.rate=v.value("rate",1.);r.offset=v.value("offset",0.);r.fade=v.value("fade",.15);
            r.loop=v.value("loop",true);r.priority=v.value("priority",0);
            demand(!r.clip.empty()&&r.clip.size()<=128&&std::isfinite(r.rate)&&r.rate>=0&&r.rate<=16&&std::isfinite(r.offset)&&r.offset>=0&&r.offset<=3600&&std::isfinite(r.fade)&&r.fade>=0&&r.fade<=10,"Invalid character state playback");
            s.states.emplace(it.key(),r);}}
    s.retargetSource=j.value("retargetSource",std::string{});
    if(j.contains("retarget")){const auto &r=j.at("retarget");fields(r,{"joints","aliases","scaleByBoneLength"});s.retarget.scaleByBoneLength=r.value("scaleByBoneLength",true);
        if(r.contains("aliases"))s.retarget.aliases=r.at("aliases").get<std::map<std::string,std::string>>();
        demand(s.retarget.aliases.size()<=128&&r.at("joints").size()<=128,"Retarget map budget exceeded");
        for(const auto &v:r.at("joints")){fields(v,{"source","target","orientation","translationScale","required"});JointMap m;
            m.source=v.at("source").get<std::string>();m.target=v.at("target").get<std::string>();m.required=v.value("required",true);m.translationScale=v.value("translationScale",1.F);
            if(v.contains("orientation")){auto q=v.at("orientation").get<std::array<float,4>>();m.orientation={q[0],q[1],q[2],q[3]};}
            s.retarget.joints.push_back(m);}}
    if(j.contains("attachments")){demand(j.at("attachments").size()<=16,"Attachment budget exceeded");
        for(const auto &v:j.at("attachments")){fields(v,{"asset","joint","translation","rotation","scale","states","event","duration"});VisualAttachment a;
            a.asset=v.at("asset").get<std::string>();a.anchor.joint=v.at("joint").get<std::string>();
            const auto vec=[](const Json &x){auto v=x.get<std::array<float,3>>();return Vec3{v[0],v[1],v[2]};};
            if(v.contains("translation"))a.anchor.offset.translation=vec(v.at("translation"));
            if(v.contains("scale"))a.anchor.offset.scale=vec(v.at("scale"));
            if(v.contains("rotation")){auto q=v.at("rotation").get<std::array<float,4>>();a.anchor.offset.rotation={q[0],q[1],q[2],q[3]};}
            if(v.contains("states"))a.anchor.states=v.at("states").get<std::set<std::string>>();
            if(v.contains("event"))a.event=v.at("event").get<std::string>();a.duration=v.value("duration",.2);
            demand(std::isfinite(a.duration)&&a.duration>0&&a.duration<=10&&!a.asset.empty()&&!a.anchor.joint.empty()&&a.anchor.states.size()<=64,"Invalid attachment");
            static_cast<void>(matrix(a.anchor.offset));s.attachments.push_back(a);}}
    return s;
}
} // namespace mrr::character
