// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProjectionModel.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <set>
#include <stdexcept>

namespace mrr::analysis {
namespace {
void demand(bool value,std::string_view text) {if(!value)throw std::runtime_error(std::string(text));}
float component(Vec3 p,unsigned axis) {return axis==0?p.x:axis==1?p.y:p.z;}
float half(std::uint32_t p) {return float(std::bit_cast<std::int16_t>(std::uint16_t(p)));}
float signedWord(std::uint32_t p) {return float(std::bit_cast<std::int32_t>(p));}
int drawOffset(std::uint32_t v) {return int(v&1023)-int(v&1024);}
float linear(float v) {return v<=.04045F?v/12.92F:std::pow((v+.055F)/1.055F,2.4F);}
bool finite(Vec3 p) {return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
}
void validateProjectionModel(const ProjectionModelRule& r,bool complete) {
    demand(r.version==1&&r.age<=4&&r.programCounter&&r.source,"Invalid projection-model identity/version/age");
    demand(r.axes[0]<3&&r.axes[1]<3&&r.axes[0]!=r.axes[1],"Projection grid requires two distinct native axes");
    demand(r.grid[0]>=2&&r.grid[0]<=64&&r.grid[1]>=2&&r.grid[1]<=64&&
        (r.grid[0]-1)*(r.grid[1]-1)<=1024,"Projection-model grid exceeds source budget");
    demand(r.viewport[0]>=32&&r.viewport[0]<=2048&&r.viewport[1]>=32&&r.viewport[1]<=2048,
        "Invalid projection-model viewport");
    demand(std::isfinite(r.minimum.x)&&std::isfinite(r.minimum.y)&&std::isfinite(r.step)&&r.step>0&&r.step<=65535&&
        std::isfinite(r.scale)&&r.scale>=.00001F&&r.scale<=10,"Invalid native model units/grid");
    demand(r.minimum.x>=-32768&&r.minimum.y>=-32768&&
        r.minimum.x+r.step*float(r.grid[0]-1)<=32767&&r.minimum.y+r.step*float(r.grid[1]-1)<=32767,
        "Projection-model grid exceeds native input domain");
    demand(r.evidence.size()<=1024,"Projection-model evidence exceeds limit");
    if(complete)demand((r.review==Review::userVerified||r.review==Review::automaticallyValidated)&&!r.evidence.empty(),
        "Projection-model activation requires reviewed evidence");
}
std::shared_ptr<const Graphics3DFrame> reconstructProjectionModel(const Graphics3DFrame& raw,const ProjectionModelRule& r) {
    validateProjectionModel(r,true);
    demand(raw.protocol=="PS1 GP0 / GTE"&&raw.sourceFrame&&raw.commandStreamComplete&&
        !raw.dropped&&!raw.unsupportedCommands&&raw.sourceProjection&&
        raw.sourceProjection->sourceFrame==raw.sourceFrame,"Complete current source-model evidence unavailable");
    demand(raw.sourceFrame>=r.age&&!raw.sourceProjection->incompleteCaptures,"Incomplete GTE history; native fallback retained");
    const auto expected=(r.grid[0]-1)*(r.grid[1]-1);
    std::vector<bool> cells(expected);
    std::vector<std::optional<Vec3>> nodes(std::size_t(r.grid[0])*r.grid[1]);
    std::optional<std::array<std::uint32_t,11>> transform;
    std::optional<std::array<std::uint32_t,9>> textureState;
    std::optional<std::array<int,2>> drawingOrigin;
    const CapturedTexture* image{};
    std::vector<std::pair<const SourceProjectionCandidate*,const SourcePrimitive*>> selected;
    for(const auto& c:raw.sourceProjection->candidates) {
        if(c.age!=r.age||c.vertexCount!=4||
           std::ranges::any_of(c.programCounter,[&](unsigned pc){return pc!=r.programCounter;}))continue;
        demand(c.observationFrame==raw.sourceFrame-r.age&&c.primitive<raw.primitives.size(),"Invalid source-model frame/primitive association");
        const auto& p=raw.primitives[c.primitive];
        demand(p.order==c.primitive&&p.kind==SourcePrimitiveKind::quad&&p.vertexCount==4,"Source-model quad identity differs");
        std::array<std::array<unsigned,2>,4> indices{};
        bool inside=true;
        for(unsigned v=0;v<4;++v) {
            demand(finite(c.input[v]),"Nonfinite native model input");
            const std::array<float,2> q{(component(c.input[v],r.axes[0])-r.minimum.x)/r.step,
                                       (component(c.input[v],r.axes[1])-r.minimum.y)/r.step};
            for(unsigned axis=0;axis<2;++axis) {
                if(!std::isfinite(q[axis])||q[axis]<0||q[axis]>float(r.grid[axis]-1)||
                   std::abs(q[axis]-std::round(q[axis]))>.0001F) {inside=false;break;}
                indices[v][axis]=unsigned(std::lround(q[axis]));
            }
        }
        if(!inside)continue;
        demand(p.textured&&!p.semiTransparent&&!p.pageTexture.empty(),"Selected source model needs qualified opaque texture data");
        const std::array origin{drawOffset(p.nativeState[9]),drawOffset(p.nativeState[10])};
        if(drawingOrigin)demand(*drawingOrigin==origin,"Conflicting GPU drawing origins within the selected model");
        drawingOrigin=origin;
        std::set<std::array<unsigned,2>> corners(indices.begin(),indices.end());
        const auto minX=std::ranges::min(indices,{},[](const auto& x){return x[0];})[0];
        unsigned minY=r.grid[1];for(const auto& at:indices)minY=std::min(minY,at[1]);
        demand(corners.size()==4&&minX+1<r.grid[0]&&minY+1<r.grid[1]&&
            corners.contains({minX,minY})&&corners.contains({minX+1,minY})&&
            corners.contains({minX,minY+1})&&corners.contains({minX+1,minY+1}),"Source quad is not one complete grid cell");
        const auto cell=minY*(r.grid[0]-1)+minX;
        demand(!cells[cell],"Duplicate/conflicting source-model cell; retain native output");cells[cell]=true;
        if(transform)demand(*transform==c.transform,"Conflicting model/view transforms within the selected group");
        transform=c.transform;
        std::array<std::uint32_t,9> state{};std::copy_n(p.nativeState.begin()+11,9,state.begin());
        if(textureState)demand(*textureState==state,"Conflicting texture sources within the selected group");
        textureState=state;
        const auto found=std::ranges::find(raw.sourcePages,p.pageTexture,&CapturedTexture::identity);
        demand(found!=raw.sourcePages.end()&&found->image.width==256&&found->image.height==256&&
            found->image.rgba.size()==256*256*4,"Complete source texture page unavailable");
        if(image)demand(image->identity==found->identity,"Conflicting source texture content");image=&*found;
        for(unsigned v=0;v<4;++v) {
            const auto node=indices[v][1]*r.grid[0]+indices[v][0];
            if(nodes[node])demand(*nodes[node]==c.input[v],"Shared model vertex disagrees across source cells");
            nodes[node]=c.input[v];
        }
        selected.emplace_back(&c,&p);
    }
    demand(selected.size()==expected&&std::ranges::all_of(cells,[](bool v){return v;})&&transform&&image,
        "Selected model is incomplete; no missing depth or geometry is invented");
    const auto& t=*transform;
    std::array<float,9> matrix{};for(unsigned k=0;k<9;++k)matrix[k]=half(t[k/2]>>(16*(k%2)))/4096;
    const Vec3 right{matrix[0],matrix[1],matrix[2]},down{matrix[3],matrix[4],matrix[5]},forward{matrix[6],matrix[7],matrix[8]};
    const auto determinant=dot(right,cross(down,forward));
    demand(std::abs(dot(right,right)-1)<.005F&&std::abs(dot(down,down)-1)<.005F&&
        std::abs(dot(forward,forward)-1)<.005F&&std::abs(dot(right,down))<.005F&&
        std::abs(dot(right,forward))<.005F&&std::abs(dot(down,forward))<.005F&&
        std::abs(determinant-1)<.005F,"Source transform is not a supported rigid model/view basis");
    demand(std::abs(signedWord(t[8])/65536-float(r.viewport[0])*.5F)<.0001F&&
        std::abs(signedWord(t[9])/65536-float(r.viewport[1])*.5F)<.0001F&&t[10]>0,
        "Off-center or missing source projection is unsupported by this model contract");
    const Vec3 translation{signedWord(t[5])*r.scale,signedWord(t[6])*r.scale,signedWord(t[7])*r.scale};
    CameraState camera;camera.projection=Projection::perspective;
    camera.eye=(cross(down,forward)*(-translation.x)+cross(forward,right)*(-translation.y)+cross(right,down)*(-translation.z))*(1/determinant);
    camera.up=down*-1;camera.target=camera.eye+forward;
    camera.verticalFov=2*std::atan(float(r.viewport[1])/(2*float(t[10])));
    camera.nearPlane=.01F;camera.farPlane=1000000; // Authored presentation clipping, not emulated Z behavior.
    demand(camera.verticalFov>.01F&&camera.verticalFov<3.1F,"Source projection outside supported FOV");
    auto result=std::make_shared<Graphics3DFrame>();result->sourceFrame=raw.sourceFrame;
    result->confidence=GraphicsConfidence::partial;result->cameraProvenance=GraphicsProvenance::commandStream;
    result->protocol="Reviewed source model / GTE input frame";
    result->reason="Selected grid geometry and model-frame projection qualified; game-world coordinates and native entity identity remain unavailable";
    result->camera=camera;result->clip=clipFromWorld(camera,float(r.viewport[0])/float(r.viewport[1]));
    result->textures.push_back(*image);
    GeometryDraw draw;draw.source=r.source;draw.space=CoordinateSpace::model;draw.provenance=GraphicsProvenance::profile;
    draw.geometry="source-model/"+std::to_string(r.source);draw.texture=image->identity;
    draw.material.color={1,1,1};draw.material.lighting=0;draw.material.alpha=Material::Alpha::mask;
    draw.colorProvenance=draw.uvProvenance=GraphicsProvenance::commandStream;
    draw.bounds={*nodes.front()*r.scale,*nodes.front()*r.scale};
    float maximumError{};
    for(const auto& [candidate,primitive]:selected) {
        const auto base=std::uint16_t(draw.mesh.vertices.size());
        std::array<Vec3,4> positions{};
        for(unsigned v=0;v<4;++v)positions[v]=candidate->input[v]*r.scale;
        const auto normal=normalized(cross(positions[1]-positions[0],positions[2]-positions[0]),{0,1,0});
        for(unsigned v=0;v<4;++v) {
            const auto point=projectToNdc(result->clip,positions[v]);demand(point.has_value(),"Source-model point is behind the derived camera");
            const auto px=(point->x+1)*float(r.viewport[0])*.5F,py=(point->y+1)*float(r.viewport[1])*.5F;
            const auto sx=primitive->positions[v].x-drawOffset(primitive->nativeState[9]),
                       sy=primitive->positions[v].y-drawOffset(primitive->nativeState[10]);
            const auto error=std::hypot(px-sx,py-sy);
            demand(std::isfinite(error)&&error<=2,"Independent camera/GP0 projection exceeds two pixels");maximumError=std::max(maximumError,error);
            const auto color=primitive->rawTexture?Vec3{1,1,1}:Vec3{
                linear(primitive->colors[v].x*(255.F/128)),linear(primitive->colors[v].y*(255.F/128)),linear(primitive->colors[v].z*(255.F/128))};
            draw.mesh.vertices.push_back({positions[v],normal,{(primitive->uv[v].x+.5F)/256,(primitive->uv[v].y+.5F)/256},color});
            const auto& p=positions[v];draw.bounds.min={std::min(draw.bounds.min.x,p.x),std::min(draw.bounds.min.y,p.y),std::min(draw.bounds.min.z,p.z)};
            draw.bounds.max={std::max(draw.bounds.max.x,p.x),std::max(draw.bounds.max.y,p.y),std::max(draw.bounds.max.z,p.z)};
        }
        for(const auto index:{0,1,2,1,3,2})draw.mesh.indices.push_back(std::uint16_t(base+index));
    }
    result->draws.push_back(std::move(draw));result->nativeTriangles=expected*2;result->nativeTexturedTriangles=expected*2;
    result->modelQualification=ModelGeometryQualification{raw.sourceFrame-r.age,expected,unsigned(nodes.size()),r.viewport[0],r.viewport[1],maximumError,r.evidence};
    return result;
}
} // namespace mrr::analysis
