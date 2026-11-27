// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/UIDemoDecoder.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
#include <ModernRetro3dRenderer/UI.hpp>
#include <algorithm>
#include <bit>
#include <numbers>
#include <tuple>

namespace mrr {
UIDemoDecoder::UIDemoDecoder(const ICartridgeBackend& backend,const DecoderMemory& memory):backend_(backend){
    compatible_=backend.cartridge()&&backend.cartridge()->sha256==uiDemoSha256&&memory.id==uiDemoDecoderId&&memory.region=="cpu-ram"&&memory.offset==1024&&memory.size==64&&memory.version==1;
    reset();
}
void UIDemoDecoder::reset()noexcept{cached_.reset();frame_.reset();damage_=dialogue_=0;status_=compatible_?DecodeStatus::waiting:DecodeStatus::incompatible;diagnostic_=compatible_?"Waiting for original UI20 packet":"Exact original UI20 content/contract unavailable";}
std::optional<FrameState> UIDemoDecoder::decode()const{
    if(!compatible_||!backend_.cartridge()||backend_.cartridge()->sha256!=uiDemoSha256)return {};
    const auto number=backend_.frameNumber();const auto* native=std::get_if<std::uint64_t>(&number);if(!native||!*native)return {};
    if(frame_==*native)return cached_;const bool prior=cached_.has_value();frame_=*native;cached_.reset();
    const auto unavailable=[&](DecodeStatus status,std::string text)->std::optional<FrameState>{status_=status;diagnostic_=std::move(text);return {};};
    std::array<std::byte,64> bytes{};if(!std::holds_alternative<std::monostate>(backend_.readMemory("cpu-ram",1024,bytes)))return unavailable(DecodeStatus::invalid,"UI20 published RAM unavailable");
    const auto b=[&](unsigned i){return std::to_integer<unsigned>(bytes[i]);};const auto u16=[&](unsigned i){return b(i)|(b(i+1)<<8);};
    if(b(0)!='U'||b(1)!='I'||b(2)!='2'||b(3)!='0'||!u16(6))return unavailable(DecodeStatus::waiting,"UI20 normal boot not committed yet");
    if(b(4)!=1||b(5)!=64||u16(6)!=u16(62)||b(8)<16||b(8)>240||b(9)<100||b(9)>160||b(11)>1||b(12)<1||b(12)>3||b(13)!=3||b(14)>9||b(15)>1||b(16)>2||b(17)>3||b(18)>1||b(19)!=(b(8)>128?b(8)-128:0)||b(20)>4||b(21)>12||b(22)<143||b(22)>224||b(23)>3||b(24)>1||b(25)>1||b(27)!=1||b(30)!=1)return unavailable(DecodeStatus::invalid,"UI20 packet fields or commit invalid");
    const auto hardware=readNesGraphics(backend_);if(!hardware||hardware->frame!=*native)return unavailable(DecodeStatus::waiting,"Same-frame NES observations unavailable");
    const auto verify=[&](unsigned first,unsigned count,unsigned x,unsigned y,unsigned width,unsigned tile,bool visible,unsigned palette){
        for(unsigned i=0;i<count;++i){auto s=hardware->sprite(first+i);if(!s||s->hidden==visible)return false;if(!visible)continue;
            if(s->x!=x+(i%width)*8||s->y!=y+(i/width)*8||s->tile!=tile+i||s->palette!=palette||s->height!=8||s->flipX||s->flipY)return false;
        }return true;
    };
    const bool playing=!b(15);
    if(!verify(0,16,b(8)-b(19)-16,b(9)-32,4,0,playing,0)||
       !verify(16,16,b(22)-b(19)-16,128,4,16,playing&&b(23)>0,1)||
       !verify(32,4,24,64,2,4,playing,2))return unavailable(DecodeStatus::waiting,"Committed UI20 positions do not yet match rendered composite OAM; native fallback");
    FrameState frame;frame.number=*native;frame.sourceFrame=u16(6);frame.sceneId="signal-interface";
    const auto info=backend_.systemInformation();frame.simulationSeconds=double(*native)*info.frameRateDenominator/info.frameRateNumerator;
    const auto point=[](float x,float y){return Vec3{x/16,(160-y)/16,0};};
    const auto actor=[&](ObjectId id,ObjectType type,unsigned x,unsigned y,unsigned health,unsigned maximum,bool visible){
        ObjectState o{id,type,{point(float(x),float(y))}};o.visible=visible;
        o.actor=ActorState{type==ObjectType::player?ActorKind::player:ActorKind::patrol,ActorAction::idle,AiState::patrol,health,maximum,true,0,{}, {}};
        auto p=o.transform.position;o.actor->bounds={p-Vec3{1,0,.1F},p+Vec3{1,23.F/16,.1F}};return o;
    };
    auto player=actor(1,ObjectType::player,b(8),b(9),b(12),3,playing);player.actor->grounded=b(11)!=0;
    player.actor->action=b(20)==1?ActorAction::walk:b(20)==2?ActorAction::jump:b(20)==3?ActorAction::attack:b(20)==4?ActorAction::hurt:ActorAction::idle;
    const std::array clips{"idle","walk","jump","attack","hurt"};player.animation=AnimationState{clips[b(20)],frame.simulationSeconds,false};player.transform.rotation.y=(b(25)?-1:1)*std::numbers::pi_v<float>/2;
    frame.objects.push_back(std::move(player));auto boss=actor(2,ObjectType::enemy,b(22),160,b(23),3,playing&&b(23)>0);
    // The original game's contact-damage counter is authoritative. This selects
    // an authored contact pose; it does not claim a recovered native attack phase.
    const bool contact=prior&&damage_!=b(28);boss.actor->action=contact?ActorAction::attack:ActorAction::walk;
    boss.animation=AnimationState{contact?"attack":"walk",frame.simulationSeconds,false};frame.objects.push_back(std::move(boss));
    frame.objects.push_back({3,ObjectType::other,{point(32,80)}, {},{},playing,SpriteState{"ui20-oam",32}});
    frame.player=PlayerState{1,b(11)!=0,0};auto center=point(float(b(19)+128),120);
    frame.camera=CameraState{center+Vec3{0,0,12},center,Projection::orthographic};frame.camera->orthoHeight=15;
    frame.graphics=GraphicsState{};frame.graphics->tilemaps.push_back({{.25F,-.25F,0},{.5F,.5F,.5F},48,1,std::vector<std::uint32_t>(48,1)});
    auto observed=std::make_shared<ObservedSpriteFrame>();observed->graphics=std::make_shared<const GraphicsFrameState>(nesGraphicsFrame(*hardware));observed->origin=point(float(b(19)),0);observed->unitsPerPixel=1.F/16;
    for(auto [id,start,count]:{std::tuple{1U,0U,16U},std::tuple{2U,16U,16U},std::tuple{3U,32U,4U}}){CompositeSpriteGroup group;group.object=id;group.verified=true;group.provenance="Exact UI20 source code + committed same-frame OAM tile/position/palette membership";for(unsigned i=0;i<count;++i)group.members.push_back(start+i);observed->groups.push_back(std::move(group));}
    frame.observedSprites=std::move(observed);
    auto ui=std::make_shared<UIFrameState>();ui->sourceFrame=*native;ui->width=256;ui->height=240;ui->scene="signal-interface";ui->separableRegions=true;ui->provenance="Exact original UI20 v1 source-owned published packet; reserved flat UI regions contain no world sprites";
    const auto element=[&](std::string id,UICategory category,Rect2D region,bool visible)->UIElementState&{UIElementState e;e.id=std::move(id);e.category=category;e.confidence=UIConfidence::verified;e.provenance="Original UI20 v1 published field and exact source string table";e.sourceFrame=*native;e.originalRegion=region;e.visible=visible;ui->elements.push_back(std::move(e));return ui->elements.back();};
    auto& hp=element("health",UICategory::hud,{0,0,128,32},true);hp.value=b(12);hp.maximum=b(13);hp.text="HP";
    auto& ammo=element("ammo",UICategory::hud,{128,0,128,32},true);ammo.value=b(14);ammo.maximum=9;ammo.text="AMMO";
    auto& menu=element("menu",UICategory::menu,{0,64,256,64},b(15));menu.text="SIGNAL CONTROL";menu.phase=float(b(26))/255;
    constexpr std::array names{"RESUME","INVENTORY","DIALOGUE"};
    for(unsigned i=0;i<3;++i){auto& item=element("menu-"+std::to_string(i),UICategory::menu,{48,float(80+i*16),160,8},b(15));item.text=names[i];item.selected=b(16)==i;item.value=i;}
    constexpr std::array messages{"THE GATE IS OPEN.","KEEP YOUR FEET HERE.","END OF MESSAGE."};
    auto& dialogue=element("dialogue",UICategory::dialogue,{0,184,256,24},b(17)>0);if(b(17)){dialogue.text=messages[b(17)-1];dialogue.textId="message-"+std::to_string(b(17));}
    auto& portrait=element("portrait",UICategory::portrait,{16,184,8,8},b(17)>0);portrait.value=b(30);portrait.textId="signal-guide";
    auto& inventory=element("inventory",UICategory::menu,{0,208,256,24},b(18));inventory.text="ITEMS: SIGNAL KEY";
    auto& transition=element("transition",UICategory::transition,{0,64,256,64},b(15)&&b(26)<255);transition.phase=1-float(b(26))/255;
    frame.ui=std::move(ui);
    if(prior&&damage_!=b(28))frame.events.push_back({GameplayEventType::damage,1,(*native<<8)|b(28),{},frame.objects[0].transform.position});
    damage_=b(28);dialogue_=b(29);status_=DecodeStatus::ready;diagnostic_="UI20 verified source values and OAM membership; source-index color styling is authored, not native RGB recovery";cached_=frame;return frame;
}
} // namespace mrr
