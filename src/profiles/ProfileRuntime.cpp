#include <ModernRetro3dRenderer/ProfileRuntime.hpp>

#include <iostream>
#include <algorithm>
#include <stdexcept>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <chrono>

namespace mrr {

struct ProfileRuntime::Resource {
    IRenderer& renderer;
    std::shared_ptr<const ProfileAsset> asset;
    AssetHandles handles;
    ~Resource() {
        try {
            if (handles.mesh) { renderer.releaseMesh(handles.mesh); }
            for(auto mesh:handles.primitives)renderer.releaseMesh(mesh);
            if (handles.texture) { renderer.releaseSpriteTexture(handles.texture); }
        } catch (const std::exception& e) { std::cerr << "Releasing profile asset: " << e.what() << '\n'; }
    }
};

struct ProfileRuntime::Live {
    std::vector<std::shared_ptr<Resource>> resources;
    std::optional<ProfilePresentation> presentation;
};
struct ProfileRuntime::Preparation {
    struct Request {std::string id,backend,content,sha256,game;std::uint64_t generation{};std::size_t budget{};};
    struct Result {Request request;std::shared_ptr<const PreparedProfile> profile;std::string error;double milliseconds{};};
    mutable std::mutex mutex;std::condition_variable_any ready;
    std::optional<Request> pending;std::optional<Result> result;
    std::uint64_t generation{},active{};bool busy{};
    // Declared last: joins before mutex, condition and result storage are destroyed.
    std::jthread worker;
    explicit Preparation(std::filesystem::path root):worker([this,root=std::move(root)](std::stop_token stop){
        std::unique_ptr<ProfileManager> manager;
        while(!stop.stop_requested()) {
            Request request;
            {std::unique_lock lock(mutex);if(!ready.wait(lock,stop,[&]{return pending.has_value();}))return;
                request=std::move(*pending);pending.reset();busy=true;active=request.generation;}
            Result output;output.request=request;const auto start=std::chrono::steady_clock::now();
            try {
                if(!manager)manager=std::make_unique<ProfileManager>(root);
                output.profile=manager->prepare(request.id);std::size_t bytes=output.profile->sourceJson.size();
                for(auto &[name,a]:output.profile->assets){(void)name;bytes+=a->image.rgba.size()+a->mesh.vertices.size()*sizeof(MeshVertex)+a->mesh.indices.size()*2;
                    if(a->skeleton){for(auto &p:a->skeleton->primitives)bytes+=p.mesh.vertices.size()*sizeof(MeshVertex)+p.mesh.indices.size()*2;
                        for(auto &c:a->skeleton->clips)for(auto &ch:c.channels)bytes+=ch.times.size()*sizeof(float)+ch.values.size()*sizeof(ch.values[0]);}}
                if(bytes>request.budget)throw std::runtime_error("Prepared asset payload exceeds decoded budget");
            }catch(const std::exception &e){output.profile.reset();output.error=e.what();}
            output.milliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            {std::lock_guard lock(mutex);busy=false;if(request.generation==generation&&!stop.stop_requested())result=std::move(output);}
        }
    }){}
    ~Preparation(){worker.request_stop();ready.notify_all();}
};

ProfileRuntime::ProfileRuntime(std::filesystem::path root, IRenderer& renderer, const SpriteAtlas* demoAtlas,
                               TextureId demoTexture)
    : manager_(std::move(root)), renderer_(renderer), demoAtlas_(demoAtlas), demoTexture_(demoTexture) {}
ProfileRuntime::~ProfileRuntime() = default;
bool ProfileRuntime::activateFrom(const std::filesystem::path& root,std::string_view id,std::string_view backend,std::string_view content,std::string_view sha256,std::string_view gameProfile) {
    cancelPreparation();
    try {ProfileManager next(root);auto prepared=next.prepare(id);if(!activatePrepared(std::move(prepared),id,backend,content,sha256,gameProfile))return false;manager_.swap(next);return true;}
    catch(const std::exception& e){message_="Project presentation: "+std::string(e.what());return false;}
}
ProfilePresentation* ProfileRuntime::active() noexcept { return live_ ? &*live_->presentation : nullptr; }
const ProfilePresentation* ProfileRuntime::active() const noexcept { return live_ ? &*live_->presentation : nullptr; }

bool ProfileRuntime::activate(std::string_view id, std::string_view backend, std::string_view content, std::string_view sha256,
                              std::string_view gameProfile) {
    cancelPreparation();
    try{return activatePrepared(manager_.prepare(id),id,backend,content,sha256,gameProfile);}
    catch(const std::exception &e){message_="Profile "+std::string(id)+": "+e.what();return false;}
}
bool ProfileRuntime::activatePrepared(std::shared_ptr<const PreparedProfile> profile,std::string_view id,std::string_view backend,std::string_view content,std::string_view sha256,std::string_view gameProfile) {
    try {
        if ((!gameProfile.empty() && profile->game != gameProfile) || !profile->appliesTo(backend, content, sha256)) {
            throw std::runtime_error("Profile targets a different game or ROM revision");
        }
        auto staged = std::make_unique<Live>();
        ProfileHandles handles;
        std::erase_if(cache_, [](const auto& entry) { return entry.second.expired(); });
        for (const auto& [name, asset] : profile->assets) {
            if (!asset->builtin.empty()) {
                if (demoTexture_) { handles.emplace(name, AssetHandles{demoTexture_}); }
                else if (profile->fallback == Fallback::reject) { throw std::runtime_error("Packaged robot atlas unavailable"); }
                continue;
            }
            auto resource = cache_[asset.get()].lock();
            if(!resource&&!asset->dependencies.empty())for(const auto &[identity,entry]:cache_) {
                (void)identity;auto existing=entry.lock();if(!existing||!existing->asset)continue;const auto &other=*existing->asset;
                if(other.kind==asset->kind&&other.linear==asset->linear&&other.image.width==asset->image.width&&other.image.height==asset->image.height&&other.dependencies==asset->dependencies&&other.processingIdentity==asset->processingIdentity){resource=std::move(existing);break;}
            }
            if (!resource) {
                resource = std::shared_ptr<Resource>(new Resource{renderer_, asset, {}});
                if (asset->kind == "mesh") {
                    resource->handles.mesh = renderer_.uploadMesh(asset->mesh);
                    if (!resource->handles.mesh) { throw std::runtime_error("Renderer returned an invalid mesh handle"); }
                } else if(asset->kind=="skeletal") {
                    for(auto &p:asset->skeleton->primitives) {
                        const auto mesh=renderer_.uploadMesh(p.mesh);
                        if(!mesh)throw std::runtime_error("Renderer returned invalid skeletal mesh handle");
                        resource->handles.primitives.push_back(mesh);
                    }
                } else {
                    resource->handles.texture = asset->linear ? renderer_.uploadDataTexture(asset->image) :
                        renderer_.uploadSpriteTexture(asset->image);
                    if (!resource->handles.texture) { throw std::runtime_error("Renderer returned an invalid texture handle"); }
                }
                cache_[asset.get()] = resource;
            }
            handles.emplace(name, resource->handles);
            staged->resources.push_back(std::move(resource));
        }
        TextureId genericTexture = demoTexture_;
        if (!genericTexture && profile->fallback == Fallback::genericSprite) {
            auto resource = std::shared_ptr<Resource>(new Resource{renderer_, {}, {}});
            resource->handles.texture = renderer_.uploadSpriteTexture({1, 1, {255, 255, 255, 255}});
            if (!resource->handles.texture) { throw std::runtime_error("Renderer returned an invalid placeholder texture"); }
            genericTexture = resource->handles.texture;
            staged->resources.push_back(std::move(resource));
        }
        if (profile->graphics.enabled && profile->graphics.particleBudget) {
            auto resource=particleResource_.lock();
            if (!resource) {
                resource=std::shared_ptr<Resource>(new Resource{renderer_,{},{}});
                resource->handles.texture=renderer_.uploadSpriteTexture(particleImage());
                if (!resource->handles.texture) { throw std::runtime_error("Invalid particle texture handle"); }
                particleResource_=resource;
            }
            handles.emplace("$particles",resource->handles);
            staged->resources.push_back(std::move(resource));
        }
        staged->presentation.emplace(profile, std::move(handles), demoAtlas_, genericTexture);
        if(active()&&active()->profile().game==profile->game&&active()->profile().backend==profile->backend)
            staged->presentation->preservePlaybackFrom(*active());
        // Build all potentially throwing status text before publishing the candidate.
        message_ = "Active: " + profile->name;
        const bool characterProfile=(profile->defaults&&profile->defaults->character)||std::ranges::any_of(profile->rules,[](const auto &rule){return rule.appearance.character.has_value();});
        if(active()&&(active()->profile().game!=profile->game||active()->profile().backend!=profile->backend))characterResources_.clear();
        if(characterProfile)for(const auto &resource:staged->resources) {
            if(std::ranges::find(characterResources_,resource)==characterResources_.end())characterResources_.push_back(resource);
            if(characterResources_.size()>16)characterResources_.erase(characterResources_.begin());
        }
        live_.swap(staged);
        return true;
    } catch (const std::exception& error) {
        message_ = "Profile " + std::string(id) + ": " + error.what();
        return false;
    }
}

void ProfileRuntime::requestActivation(std::string id,std::string backend,std::string content,std::string sha,std::string game,std::size_t budget) {
    if(id.empty()||id.size()>128||backend.size()>128||content.size()>256||sha.size()>128||game.size()>128||budget<1||budget>256*1024*1024)throw std::invalid_argument("Profile preparation request budget");
    if(!preparation_)preparation_=std::make_unique<Preparation>(manager_.root());
    auto &p=*preparation_;{std::lock_guard lock(p.mutex);const auto generation=++p.generation;p.pending=Preparation::Request{std::move(id),std::move(backend),std::move(content),std::move(sha),std::move(game),generation,budget};p.result.reset();}
    message_="Preparing visual assets; current presentation retained";p.ready.notify_one();
}
bool ProfileRuntime::pollActivation(std::string_view backend,std::string_view content,std::string_view sha,std::string_view game) {
    if(!preparation_)return false;std::optional<Preparation::Result> result;
    {std::lock_guard lock(preparation_->mutex);if(!preparation_->result)return false;result=std::move(preparation_->result);preparation_->result.reset();}
    const auto &q=result->request;preparationMs_=result->milliseconds;
    if(q.backend!=backend||q.content!=content||q.sha256!=sha||q.game!=game){message_="Prepared assets discarded after content/context change";return false;}
    if(!result->error.empty()){message_="Profile "+q.id+": "+result->error;return false;}
    const auto start=std::chrono::steady_clock::now();const bool applied=activatePrepared(std::move(result->profile),q.id,q.backend,q.content,q.sha256,q.game);
    commitMs_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return applied;
}
void ProfileRuntime::cancelPreparation()noexcept {
    if(!preparation_)return;std::lock_guard lock(preparation_->mutex);++preparation_->generation;preparation_->pending.reset();preparation_->result.reset();
}
bool ProfileRuntime::preparing()const {
    if(!preparation_)return false;std::lock_guard lock(preparation_->mutex);return preparation_->pending.has_value()||preparation_->result.has_value()||(preparation_->busy&&preparation_->active==preparation_->generation);
}
bool ProfileRuntime::preparationReady()const {
    if(!preparation_)return false;std::lock_guard lock(preparation_->mutex);return preparation_->result.has_value();
}

bool ProfileRuntime::reload(std::string_view backend, std::string_view content, std::string_view sha256) {
    if (!live_) { return false; }
    const auto id = active()->profile().id;
    return activate(id, backend, content, sha256);
}
void ProfileRuntime::deactivate() noexcept {
    cancelPreparation();
    live_.reset();
    characterResources_.clear();
    message_.clear();
}
void ProfileRuntime::swapPrepared(ProfileRuntime& other) noexcept {
    manager_.swap(other.manager_);
    cache_.swap(other.cache_);
    particleResource_.swap(other.particleResource_);
    characterResources_.swap(other.characterResources_);
    live_.swap(other.live_);
    message_.swap(other.message_);
    preparation_.swap(other.preparation_);
    std::swap(preparationMs_,other.preparationMs_);
    std::swap(commitMs_,other.commitMs_);
}

} // namespace mrr
