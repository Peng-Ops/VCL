#include "Engine/loader.h"
#include <stdexcept>
#include "Locations.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_map>

namespace VCX::Labs::NPRScene {
namespace {
using V = glm::vec3;
constexpr float tau = 6.2831853f;
constexpr int wood=0x74402c, red=0xb93224, tile=0x334354, ivory=0xffedc9,
    stone=0x99928b, lamp=0xffcc63, pine=0x245143, brass=0xd79e42;

// Batch opaque geometry by pigment. Procedural meshes use UV.x for motion
// group and UV.y for emission. Rivermeadow keeps its original texture UVs.
struct Brush {
    Engine::Scene & scene;
    std::unordered_map<int,unsigned> palette;
    float motion = 0;
    Engine::SurfaceMesh & mesh(int rgb) {
        auto [it,added]=palette.emplace(rgb,unsigned(scene.Models.size()));
        if (added) {
            auto & m=scene.Materials.emplace_back();
            m.Blend=Engine::BlendMode::Opaque;
            m.Albedo.Fill(glm::vec4(float(rgb>>16)/255,float((rgb>>8)&255)/255,float(rgb&255)/255,1));
            scene.Models.emplace_back().MaterialIndex=it->second;
        }
        return scene.Models[it->second].Mesh;
    }
    void tri(V a,V b,V c,int color) {
        V n=glm::cross(b-a,c-a);
        if (glm::dot(n,n)<1e-12f) return;
        n=glm::normalize(n);
        auto & m=mesh(color);
        for (V p : {a,b,c}) {
            m.Indices.push_back(unsigned(m.Positions.size()));
            m.Positions.push_back(p);
            m.Normals.push_back(n);
            m.TexCoords.emplace_back(motion,color==lamp?1.f:0.f);
        }
    }
    void quad(V a,V b,V c,V d,int col) {
        tri(a,b,c,col); tri(a,c,d,col);
    }
    void block(V p,V x,V y,V z,int col) {
        for (float k : {-1.f,1.f}) {
            V a=p+k*x,b=p+k*y,c=p+k*z;
            quad(a-y-k*z,a+y-k*z,a+y+k*z,a-y+k*z,col);
            quad(b-z-k*x,b+z-k*x,b+z+k*x,b-z+k*x,col);
            quad(c-x-k*y,c+x-k*y,c+x+k*y,c-x+k*y,col);
        }
    }
    void box(V p,V size,int col) {
        block(p,{size.x/2,0,0},{0,size.y/2,0},{0,0,size.z/2},col);
    }
    void beam(V a,V b,float r,int col) {
        V d=(b-a)*.5f;
        V x=glm::normalize(glm::cross(d,std::abs(d.y)<.99f*glm::length(d)?V(0,1,0):V(0,0,1)));
        block(a+d,x*r,d,glm::normalize(glm::cross(x,d))*r,col);
    }
    void taper(V p,float r,float top,float h,int col,int sides=12) {
        V q=p+V(0,h,0);
        for(int i=0;i<sides;++i) {
            float a=tau*i/sides,b=tau*(i+1)/sides;
            V u(cosf(a),0,sinf(a)),v(cosf(b),0,sinf(b));
            quad(p+r*u,q+top*u,q+top*v,p+r*v,col);
            tri(q,q+top*v,q+top*u,col);
            tri(p,p+r*u,p+r*v,col);
        }
    }
    void crown(V p,float r,float h,int col) {
        taper(p-V(0,h*.45f,0),.21f*r,r,.45f*h,col,7);
        taper(p,r,r*.52f,h*.42f,col,7);
        taper(p+V(0,h*.42f,0),r*.52f,0,h*.1f,col,7);
    }
};

struct World : Brush {
    int id;
    std::mt19937 rng;
    World(Engine::Scene & scene,int i):Brush{scene},id(i),rng(9421+i) {}
    // Kenney uses flat pigments or palette UVs. Sample each face once and
    // merge repeated placements into the same draw batches as the terrain.
    std::unordered_map<std::string,Engine::Scene> assets;
    void place(std::string const & name,V pos,V scale,float yaw=0,int foliage=0) {
        auto [it,first]=assets.try_emplace(name);
        if(first) {
            it->second=Engine::LoadScene("assets/scenes/gallery/"+name+".yaml");
            if(it->second.Models.empty()) throw std::runtime_error("Cannot load gallery mesh: "+name);
        }
        float c=cosf(yaw),sn=sinf(yaw);
        auto transform=[&](V v) {
            v*=scale;
            return pos+V(c*v.x+sn*v.z,v.y,c*v.z-sn*v.x);
        };
        for(auto const & model:it->second.Models) {
            auto const & m=model.Mesh;
            auto const & tex=it->second.Materials.at(model.MaterialIndex).Albedo;
            for(size_t i=0;i<m.Indices.size();i+=3) {
                auto a=m.Indices[i],b=m.Indices[i+1],e=m.Indices[i+2];
                auto uv=m.IsTexCoordAvailable()?(m.TexCoords[a]+m.TexCoords[b]+m.TexCoords[e])/3.f:glm::vec2(0);
                uv=glm::clamp(uv,glm::vec2(0),glm::vec2(.99999f));
                auto rgb=tex.At(size_t(uv.x*tex.GetSizeX()),size_t(uv.y*tex.GetSizeY()));
                int col=(int(rgb.r*255+.5f)<<16)|(int(rgb.g*255+.5f)<<8)|int(rgb.b*255+.5f);
                if(foliage) col=rgb.g>rgb.r?foliage:wood;
                if(name=="torii") {
                    float y=(m.Positions[a].y+m.Positions[b].y+m.Positions[e].y)/3.f;
                    col=y>4.73f || y<.39f?tile:0xd43218;
                }
                if(name=="crops_wheatStageB") col=0xffce50;
                if(name=="train-locomotive-a" && rgb.g>rgb.r*1.15f) col=red;
                if(name=="train-locomotive-passenger-a" && rgb.r>.65f && rgb.g>.65f && rgb.b>.65f) col=0xc43822;
                if(name=="tower-middle-windows" && rgb.r>.54f && rgb.g>.46f)
                    col=pos.y<18?red:ivory;
                if(name=="roof-gable") col=id==3?tile:red;
                if(name=="rock_largeA" || name=="rock_largeB")
                    col=rgb.r>rgb.g?0x89898c:0xb7b9b0;
                if(name=="wall-window-shutters" && rgb.b>rgb.r) col=ivory;
                tri(transform(m.Positions[a]),transform(m.Positions[b]),transform(m.Positions[e]),col);
            }
        }
    }
    // Keep full UVs and smooth normals for textured meshes. Shared material
    // indices let repeated instances reuse their textures and one draw call.
    std::unordered_map<std::string,unsigned> batches;
    std::vector<int> detailTypes;
    void detail(std::string const & name,V center,V scale,float yaw=0) {
        auto [it,first]=batches.try_emplace(name,unsigned(scene.Models.size()));
        if(first) {
            std::string dir="assets/scenes/gallery/detail/"+name+"/";
            auto & asset=assets[name];
            asset=Engine::LoadScene(dir+"mesh.yaml");
            if(asset.Models.size()!=1 || !asset.Models[0].Mesh.IsTexCoordAvailable()
                || !asset.Models[0].Mesh.IsNormalAvailable())
                throw std::runtime_error("Missing textured gallery mesh: "+name);
            auto & mat=asset.Materials.at(asset.Models[0].MaterialIndex);
            mat.Normal=Engine::LoadImageRGBA(dir+"normal.jpg");
            if (std::filesystem::exists(dir+"orm.jpg"))
                mat.PBR=Engine::LoadImageRGBA(dir+"orm.jpg");
            if(mat.Albedo.GetSizeX()<2 || mat.Normal.GetSizeX()<2)
                throw std::runtime_error("Missing textures: "+name);
            mat.Blend=Engine::BlendMode::Opaque;
            scene.Materials.push_back(std::move(mat));
            scene.Models.emplace_back().MaterialIndex=it->second;
            detailTypes.resize(scene.Materials.size());
            // Textured material families shared with landscape.frag. Type 2 also drives rotation.
            int type=1;
            if(name=="dutch-wooden-windmill") type=2;
            else if(name=="pine-tree" || name=="cypress-tree") type=3;
            else if(name=="cherry-blossom-tree") type=4;
            else if(name=="granite-cliff-rock" || name=="stone-arch-bridge" ||
                    name=="charles-bridge" || name=="mountain-valley-landscape") type=5;
            else if(name=="wooden-garden-bridge" || name=="medieval-house" || name=="shinto-shrine") type=6;
            detailTypes[it->second]=type;
        }
        auto const & src=assets.at(name).Models.front().Mesh;
        auto & dst=scene.Models[it->second].Mesh;
        unsigned offset=unsigned(dst.Positions.size());
        float c=cosf(yaw),sn=sinf(yaw);
        auto rotate=[&](V v){ return V(c*v.x+sn*v.z,v.y,c*v.z-sn*v.x); };
        for(size_t i=0;i<src.Positions.size();++i) {
            V point=center+rotate(src.Positions[i]*scale);
            if(name=="charles-bridge") point.y=std::min(point.y,12.32f);
            dst.Positions.push_back(point);
            dst.Normals.push_back(glm::normalize(rotate(src.Normals[i]/scale)));
            dst.TexCoords.push_back(src.TexCoords[i]);
        }
        // Keep masonry below the track bed. The original pedestrian tower
        // and parapets would intersect the moving train.
        for(size_t i=0;i<src.Indices.size();i+=3) {
            auto a=offset+src.Indices[i], b=offset+src.Indices[i+1], c=offset+src.Indices[i+2];
            if(name=="charles-bridge" && std::min({dst.Positions[a].y,dst.Positions[b].y,dst.Positions[c].y})>=12.32f) continue;
            dst.Indices.insert(dst.Indices.end(),{a,b,c});
        }
    }
    float randf(float a,float b) { return a+(b-a)*std::generate_canonical<float,24>(rng); }
    float path(float z) { return -4+3*sinf(z*.16f); }
    float height(float x,float z) {
        float hill=sinf(.12f*x+.06f*z)+.6f*cosf(.17f*z);
        float edge=std::max(0.f,std::sqrt(x*x+z*z)-46);
        float rim=std::min(edge,20.f)*(.14f+.042f*sinf(.16f*x)+.05f*cosf(.19f*z));
        switch(id) {
        case 0: return hill*.65f+rim;
        case 1: return 1+glm::clamp((4-z)*.23f,0.f,4.f)+
                   std::max(0.f,std::abs(x)-6)*.29f+rim-2.5f*glm::smoothstep(5.f,8.f,10-std::abs(z-10));
        case 2: return 12+hill*.7f-19*glm::smoothstep(5.f,10.f,x+3*sinf(z*.21f)+.012f*z*z);
        case 3: return 1+hill*.35f+rim+std::max(0.f,-z-18)*.25f
                       -2.8f*(1-glm::smoothstep(3.f,6.f,std::abs(z-11)));
        default: {
            float bank=-2+glm::smoothstep(3.f,26.f,std::abs(x+3*sinf(z*.13f)))*(16+hill*2)+rim;
            return glm::mix(std::min(bank,12.24f),bank,glm::smoothstep(2.f,5.f,std::abs(z)));
        }
        }
    }
    V ground(float x,float z) {return {x,height(x,z),z};}
    void terrain() {
        for(int i=-90;i<90;i++) for(int j=-90;j<90;j++) {
            float x=float(i),z=float(j);
            V a=ground(x,z),b=ground(x,z+1),c=ground(x+1,z+1),d=ground(x+1,z);
            int col=id==0?0xd6a039:id==4?0xa46732:id==3?0x477054:0x82b94f;
            if(id==2) motion=3; // Terrain tag for the chalk / grass transition
            if(id==0 && std::abs(x-path(z))<1.5f) col=0xbe8045;
            if(id==1 && std::abs(x)<2.5f) col=stone;
            quad(a,b,c,d,col);
        }
        motion=0;
        // Overlap the open sides of valley meshes beyond the walkable terrain.
        for(int i=0;i<8;i++) {
            float a=i*tau/8;
            if(id==2 && sinf(a)<.35f) continue;
            detail("mountain-valley-landscape",{-124*sinf(a),9,-124*cosf(a)},
                   {81,57+9.f*(i%3),74},a);
        }
    }
    void tree(V p,float h,int col,bool tall=false) {
        float angle=randf(0,tau);
        if(tall && glm::length(p)<31) detail("cypress-tree",p+V(0,.45f*h,0),V(h/1.92f),angle);
        else if(tall) place("tree_pineRoundA",p,V(h*.39f,h*.74f,h*.39f),angle,col);
        else if(h>7 || id==1) place("tree_detailed",p,V(h*.88f,h*.78f,h*.88f),angle,col);
        else place("tree_oak",p,V(h*1.15f,h*.82f,h*1.15f),angle,col);
    }
    void garden() {
        int colors[]={0xffb1c2,0xf584a8,0xffd4d2,0xd64524,0xee8625,0xf8be37};
        for(int i=0;i<510;i++) {
            float x=randf(-56,56),z=randf(-55,55);
            V p=ground(x,z);
            if(p.y<.4f || (id==2 && (p.y<11 || z>-12)) ||
               (id==4 && (std::abs(z)<6 || std::abs(x)<8 || (z>0 && x>0 && x<28) || (z<0 && x<0 && x>-27))) ||
               (id==0 && std::abs(x)<32 && z>-21) ||
               (id==3 && std::abs(x)<30 && z>-28) ||
               (id==1 && (std::abs(x)<13 || (z>8 && x>0 && x<16)) && z>-27)) continue;
            if(id==4 && std::abs(x)<32 && std::abs(z)<21 && i%5==0) {
                float h=randf(7,12);
                detail("pine-tree",p+V(0,.45f*h,0),V(h/1.9f),randf(0,tau));
                continue;
            }
            int col=id==1?colors[i%3]:id==4?colors[3+i%3]:i%2?pine:0x537932;
            tree(p,randf(4,10),col,id==0 || id==3);
        }
        for(int i=0;i<4600;i++) {
            float x=randf(-33,33),z=randf(-26,38);
            V p=ground(x,z);
            if(p.y<.1f || (id==2 && p.y<11) || (id==1 && std::abs(x)<3) || id==0 || id==3) continue;
            V tip=p+V(.09f,randf(.14f,.55f),0);
            tri(p-V(.11f,0,0),tip,p+V(.11f,0,0),id==4?brass:0x658733);
            if(i%7==0) taper(tip,.09f,.16f,.09f,id==1?colors[i%3]:ivory,5);
        }
    }
    void cottage(V p,float w,int roof) {
        float u=w*.5f;
        box(p+V(0,-.24f,0),{w+.14f,.68f,w+.14f},stone);
        int floors=id==3 && roof==red?2:1;
        for(int level=0;level<floors;level++) for(int side=0;side<4;side++) {
            float a=side*tau/4;
            for(int j=0;j<2;j++) {
                float offset=(j-.5f)*u;
                V q=p+V(.5f*u*cosf(a)+offset*sinf(a),level*u,-.5f*u*sinf(a)+offset*cosf(a));
                bool door=level==0 && j==0 && side==3;
                place(door?"wall-door":"wall-window-shutters",q,V(u),a);
                if(!door) {
                    V facing(cosf(a),0,-sinf(a)),right(sinf(a),0,cosf(a));
                    V center=q+u*(.406f*facing+V(0,.5f,0));
                    block(center,.016f*u*facing,{0,.18f*u,0},.2f*u*right,id==3?lamp:tile);
                    block(center+.025f*u*facing,.012f*u*facing,{0,.18f*u,0},.012f*u*right,wood);
                }
            }
        }
        V top=p+V(0,floors*u,0);
        for(float k:{-1.f,1.f})
            place("roof-gable",top+V(k*w*.25f,0,0),{u,w*.8f,w+.22f},k<0?0:tau*.5f);
        place("chimney",top+V(0,w*.18f,0),V(w*.46f));
    }
    void field() {
        for(int i=0;i<43000;i++) {
            float x=randf(-38,38),z=randf(-24,42);
            if(std::abs(x-path(z))<1.65f || x*x+z*z<12) continue;
            V p=ground(x,z),q=p+V(.17f,randf(.6f,1.16f),.05f);
            int col=i%3?0xf7c448:0xe39726;
            tri(p-V(.045f,0,0),q,p+V(.045f,0,0),col);
            V side(.092f,0,.05f);
            quad(q-side,q+V(.1f,.36f,0),q+side,q-V(0,.16f,0),i%89==0?red:i%2?0xffdf73:col);
        }
        for(int i=0;i<7;i++) tree(ground(-10-i*2.f,-3-i*2.f),randf(7,15),pine,true);
        for(int i=0;i<12;i++) {
            float z=4+2.5f*i;
            place("fence",ground(path(z)+1.15f,z),{2.5f,3.6f,2.62f},atanf(.48f*cosf(z*.16f)));
        }
        place("cart",ground(-4,4),V(2.7f),.5f);
        for(int i=0;i<560;i++) {
            float x=randf(-15,21),z=randf(4,32);
            if(std::abs(x-path(z))<1.8f) continue;
            place(i%7?"crops_wheatStageB":"flower_redA",ground(x,z),V(i%7?2.6f:5.f),randf(0,tau));
        }
        for(int i=0;i<6;i++)
            detail("medieval-house",ground(-26+i*9.f,-19-i%2*4.f)+V(0,3.1f,0),V(3.55f),.18f*(i-3));
        detail("dutch-wooden-windmill",{0,7.52f,0},V(8));
    }
    void shrine() {
        for(int i=0;i<20;i++) box({0,1.05f+i*.2f,4-i*.86f},{5,.42f,1},stone);
        detail("wooden-garden-bridge",{0,2.05f,10},{6.55f,3.3f,4.2f},tau/4);
        for(float k:{-1.f,1.f}) {
            for(int i=0;i<7;i++) {
                float z=19-i*6.f;
                if(i==1 || i==2 || (k>0 && i>=4)) continue;
                float h=randf(8,10);
                detail("cherry-blossom-tree",ground(7.f*k,z)+V(0,.46f*h,0),V(h/1.89f),k*i);
            }
        }
        for(float z:{17.f,3.f,-3.f}) {
            V p=ground(0,z);
            for(float k:{-1.f,1.f}) {
                V l=ground(3.6f*k,z);
                taper(l,.32f,.19f,1.4f,stone,6);
                box(l+V(0,1.62f,0),{.58f,.55f,.58f},lamp);
                taper(l+V(0,1.9f,0),.71f,0,.52f,tile,6);
            }
            place("torii",p,{1.48f,1.26f,1.35f});
        }
        for(int i=0;i<900;i++) {
            float x=randf(-7,7),z=randf(-14,26);
            V p=ground(x,z);
            if (std::abs(x)<2.6f || p.y<0) continue;
            crown(p+V(0,.08f,0),randf(.04f,.13f),.057f,i%2?0xf584a8:0xffd4d2);
        }
        detail("shinto-shrine",{0,11.86f,-20},V(8.7f));
    }
    void coast() {
        detail("red-lighthouse",{0,20.25f,0},V(9.3f));
        detail("medieval-house",ground(-7,4)+V(0,2.9f,0),V(3.4f));
        for(int i=-5;i<=5;i++) {
            float z=4.5f*i;
            float x=6.9f-3*sinf(z*.21f)-.012f*z*z;
            // The hero cliff uses a scanned Poly Haven asset with color,
            // tangent normal and ORM maps. Reusing it at different scales
            // keeps the coast coherent while the NPR passes remain visible.
            // The scan is authored as a long coastal shelf. Compress its
            // horizontal span while retaining the photographed vertical relief.
            detail("coastal-cliff-01",{x,4.3f,z},{.12f,.8f,.12f},i*1.73f);
        }
        for(int i=0;i<56;i++) {
            float z=randf(-30,30);
            V p(10+.015f*z*z-3*sinf(z*.21f)+randf(0,6),0,z);
            if(height(p.x,p.z)<1) place(i%2?"rock_largeA":"rock_largeB",p-V(0,.32f,0),V(randf(2,7)),randf(0,tau));
        }
        place("ship-medium",{24,-.37f,-1},V(.82f),1.12f);
        place("ship-small",{37,-.34f,-15},V(.92f),-.76f);
        place("ship-medium",{50,-.39f,18},V(1.06f),1.4f);
    }
    void village() {
        for(int i=-5;i<=5;i++) for(int j=0;j<5;j++) {
            if(std::abs(i)<=1 && j<4) continue;
            V p=ground(i*6.f+randf(-.9f,.9f),3-8.f*j+randf(-1.4f,1.4f));
            if(j<2 && std::abs(i)<=3)
                detail("medieval-house",p+V(0,2.95f,0),V(3.35f),.06f*i);
            else cottage(p,randf(3.4f,5.1f),(i+j)%3?tile:red);
        }
        detail("white-wooden-chapel",{0,10.2f,-13},V(10.35f));
        detail("stone-arch-bridge",{0,1.04f,11},{8.4f,7,7.9f},tau/4);
        for(float k:{-1.f,1.f}) {
            for(int i=0;i<5;i++) tree(ground(k*10,3-i*6.f),randf(4,8),pine,true);
            for(float z:{4.f,18.f}) {
                V base(2.9f*k,1,z);
                taper(base,.15f,.1f,2.4f,wood);
                box(base+V(0,2.6f,0),{.5f,.68f,.5f},lamp);
            }
        }
        for(int i=0;i<5;i++) tree(ground(-8-i*2.f,22+i*1.f),randf(13,23),pine,true);
    }
    void railway() {
        // Align the diagonal axis of the multi-span bridge with the tracks.
        detail("charles-bridge",{0,16.85f,0},{25,35,25},-.75f);
        box({0,12.43f,0},{114,.44f,4.1f},stone);
        constexpr float unit=2.65f;
        for(int i=-21;i<=21;i++) place("track-detailed",{i*unit,12.65f,0},V(unit),tau/4);
        motion=2;
        place("train-locomotive-a",{5.2f*unit,13.04f,0},V(unit),tau/4);
        for(int i=-2;i<2;i++)
            place("train-locomotive-passenger-a",{(i*2.6f-.15f)*unit,13.04f,0},V(unit),tau/4);
        motion=0;
    }
};
}

float TerrainHeight(int id, float x, float z) {
    if (id == 5) return .35f;
    float hill=std::sin(.12f*x+.06f*z)+.6f*std::cos(.17f*z);
    float edge=std::max(0.f,std::sqrt(x*x+z*z)-46);
    float rim=std::min(edge,20.f)*(.14f+.042f*std::sin(.16f*x)+.05f*std::cos(.19f*z));
    switch (id) {
    case 0: return hill*.65f+rim;
    case 1: return 1+glm::clamp((4-z)*.23f,0.f,4.f)+std::max(0.f,std::abs(x)-6)*.29f+rim
                  -2.5f*glm::smoothstep(5.f,8.f,10-std::abs(z-10));
    case 2: return 12+hill*.7f-19*glm::smoothstep(5.f,10.f,x+3*std::sin(z*.21f)+.012f*z*z);
    case 3: return 1+hill*.35f+rim+std::max(0.f,-z-18)*.25f
                  -2.8f*(1-glm::smoothstep(3.f,6.f,std::abs(z-11)));
    default: {
        float bank=-2+glm::smoothstep(3.f,26.f,std::abs(x+3*std::sin(z*.13f)))*(16+hill*2)+rim;
        return glm::mix(std::min(bank,12.24f),bank,glm::smoothstep(2.f,5.f,std::abs(z)));
    }
    }
}

std::vector<int> BuildLocation(int id,Engine::Scene & land,Engine::Scene & water) {
    World w(land,id);
    w.terrain();
    w.garden();
    switch(id) {
    case 0: w.field(); break;
    case 1: w.shrine(); break;
    case 2: w.coast(); break;
    case 3: w.village(); break;
    case 4: w.railway(); break;
    }
    if(id!=0) Brush{water}.quad({-240,0,-240},{-240,0,240},{240,0,240},{240,0,-240},ivory);
    w.detailTypes.resize(land.Materials.size());
    return w.detailTypes;
}
}

