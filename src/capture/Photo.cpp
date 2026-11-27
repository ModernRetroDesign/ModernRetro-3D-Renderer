// SPDX-License-Identifier: MIT
#include "SceneCaptureJson.hpp"
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <cmath>
#include <algorithm>
namespace mrr::scene_capture {
CameraState photoCamera(CameraState c,PhotoMove move) {
    const auto basis=cameraBasis(c);const auto offset=c.eye-c.target;
    if(move==PhotoMove::zoomIn||move==PhotoMove::zoomOut) {
        const auto factor=move==PhotoMove::zoomIn?.8F:1.25F;
        if(c.projection==Projection::orthographic)c.orthoHeight=std::clamp(c.orthoHeight*factor,.01F,10000.F);
        else c.eye=c.target+offset*factor;
    } else if(move==PhotoMove::panLeft||move==PhotoMove::panRight||move==PhotoMove::panUp||move==PhotoMove::panDown) {
        const auto delta=move==PhotoMove::panLeft?basis.right*-.25F:move==PhotoMove::panRight?basis.right*.25F:
            move==PhotoMove::panUp?basis.up*.25F:basis.up*-.25F;
        c.eye=c.eye+delta;c.target=c.target+delta;
    } else if(move==PhotoMove::rollLeft||move==PhotoMove::rollRight) {
        const auto angle=move==PhotoMove::rollLeft?-.08F:.08F;c.up=basis.up*std::cos(angle)+basis.right*std::sin(angle);
    } else {
        const bool vertical=move==PhotoMove::orbitUp||move==PhotoMove::orbitDown;
        if(!vertical&&move!=PhotoMove::orbitLeft&&move!=PhotoMove::orbitRight)throw std::runtime_error("Unknown photo camera move");
        const auto axis=vertical?basis.right:Vec3{0,1,0};
        const auto angle=move==PhotoMove::orbitUp?-.12F:move==PhotoMove::orbitDown?.12F:move==PhotoMove::orbitLeft?-.15F:.15F;
        c.eye=c.target+offset*std::cos(angle)+cross(axis,offset)*std::sin(angle)+axis*(dot(axis,offset)*(1-std::cos(angle)));
    }
    return c;
}
namespace {
void demand(bool value,const char *why){if(!value)throw std::runtime_error(why);}
Json settings(const Json &scene) {
    Json j;
    for(auto key:{"camera","graphics","lights","atmosphere","clearColor","pixels"})j[key]=scene.at(key);
    j["display"]=scene.contains("display")?scene.at("display"):Json(DisplaySettings{});
    return j;
}
Json metadata(const Workspace &w,std::string name,const Json &scene) {
    demand(!name.empty()&&name.size()<=96&&name.find_first_of("\r\n\0",0,3)==std::string::npos,"Bookmark name must be 1..96 bytes without control separators");
    const auto &o=w.base()->origin;
    return {{"format","mrr-private-photo-bookmark"},{"version",1},{"name",std::move(name)},
        {"capture",o.id},{"captureSha256",w.base()->fileDigest},
        {"profileRevisionSha256",project::sha256(o.profileRevisions.dump())},{"presentation",settings(scene)}};
}
Json verified(const Workspace &w,Json bookmark,const Json &current) {
    if(!bookmark.contains("format")) {
        // Legacy M27 cameras are scoped by this workspace's validated immutable base.
        auto scene=current;scene["camera"]=bookmark;
        (void)derive(w.resources(),scene);
        return metadata(w,"Legacy camera",scene);
    }
    demand(bookmark.at("format")=="mrr-private-photo-bookmark"&&bookmark.at("version")==1,"Unsupported photo bookmark");
    demand(bookmark.at("capture")==w.base()->origin.id&&bookmark.at("captureSha256")==w.base()->fileDigest&&
        bookmark.at("profileRevisionSha256")==project::sha256(w.base()->origin.profileRevisions.dump()),"Bookmark capture or profile revision mismatch");
    auto expected=metadata(w,bookmark.at("name"),current);
    demand(bookmark.size()==expected.size()+1&&bookmark.contains("project"),"Bookmark contains unknown or missing metadata");
    const auto &j=bookmark.at("presentation");
    demand(j.is_object()&&j.size()==7,"Bookmark presentation fields");
    for(auto key:{"camera","graphics","lights","atmosphere","clearColor","pixels","display"})demand(j.contains(key),"Incomplete bookmark presentation");
    return bookmark;
}
Json restored(const Workspace &w,const Json &bookmark,Json scene) {
    for(const auto &[key,value]:bookmark.at("presentation").items())scene[key]=value;
    if(scene.at("display").get<DisplaySettings>()==DisplaySettings{})scene.erase("display");
    (void)derive(w.resources(),scene);return scene;
}
}
void Workspace::saveBookmark(std::string name) {
    auto s=state();auto b=metadata(*this,std::move(name),s.at("scene"));b["project"]=session_->document().id;
    edit("Save named photo viewpoint",[&](auto &next){next["bookmarks"].push_back(b);});
}
void Workspace::restoreBookmark(std::size_t index) {
    auto s=state();auto b=verified(*this,s.at("bookmarks").at(index),s.at("scene"));
    if(b.contains("project"))demand(b.at("project")==session_->document().id,"Bookmark project identity mismatch");
    auto scene=restored(*this,b,s.at("scene"));
    edit("Restore photo viewpoint",[&](auto &next){next["scene"]=scene;});
}
void Workspace::deleteBookmark(std::size_t index) {
    edit("Delete photo viewpoint",[&](auto &next){auto &b=next["bookmarks"];demand(index<b.size(),"Unknown bookmark");b.erase(b.begin()+std::ptrdiff_t(index));});
}
void Workspace::exportBookmark(std::size_t index,const std::filesystem::path &path) const {
    auto s=state();auto b=verified(*this,s.at("bookmarks").at(index),s.at("scene"));
    if(b.contains("project"))demand(b.at("project")==session_->document().id,"Bookmark project identity mismatch");
    else b["project"]=session_->document().id;
    (void)restored(*this,b,s.at("scene"));
    auto root=path.parent_path();if(root.empty())root=std::filesystem::current_path();project::safeRoot(root);
    const auto target=project::confined(root,path.filename().generic_string());
    demand(!std::filesystem::exists(target),"Bookmark export already exists");
    const auto stage=project::confined(root,".photo-"+project::token()+".tmp");
    project::writeNew(stage,b.dump(2)+"\n");project::publishNewFile(stage,target);
}
} // namespace mrr::scene_capture
