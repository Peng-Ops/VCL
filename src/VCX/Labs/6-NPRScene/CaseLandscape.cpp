#include "Locations.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <spdlog/spdlog.h>
#include <stb_image_write.h>
#include "Engine/app.h"
#include "Engine/loader.h"
#include "Labs/Common/ImGuiHelper.h"
#include "Labs/6-NPRScene/CaseLandscape.h"

namespace VCX::Labs::NPRScene {
    CaseLandscape::CaseLandscape(int scene) :
        _surfaceProgram({ Engine::GL::SharedShader("assets/shaders/lab6/landscape.vert"), Engine::GL::SharedShader("assets/shaders/lab6/landscape.frag") }),
        _skyProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/sky.frag") }),
        _shadowProgram({ Engine::GL::SharedShader("assets/shaders/lab6/shadow.vert"), Engine::GL::SharedShader("assets/shaders/lab6/shadow.frag") }),
        _sky(Engine::GL::VertexLayout().Add<glm::vec2>("position", Engine::GL::DrawFrequency::Static, 0)),
        _flowProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/flow.frag") }),
        _paintProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/vangogh.frag") }),
        _monetProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/monet.frag") }),
        _toonProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/toon.frag") }),
        _mangaProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/manga.frag") }),
        _kuwaharaProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/kuwahara.frag") }),
        _aoProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/ao.frag") }),
        _temporalProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/temporal.frag") }),
        _bloomProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/bloom.frag") }) {
        std::array<glm::vec2, 3> const triangle { glm::vec2(-1,-1), glm::vec2(3,-1), glm::vec2(-1,3) };
        _sky.UpdateVertexBuffer("position", Engine::make_span_bytes<glm::vec2>(triangle));
        _frame.GetColorAttachment().UpdateSampler({ .MinFilter=Engine::GL::FilterMode::Linear, .MagFilter=Engine::GL::FilterMode::Linear });
        _geometry.GetDepthStencilAttachment().SetUnit(2);
        _geometry.GetColorAttachment<1>().SetUnit(4);
        _mirror.GetColorAttachment().SetUnit(5);
        _surfaceProgram.GetUniforms().SetByName("u_Mirror", 5);
        _toonProgram.GetUniforms().SetByName("u_Normal", 4);
        _mangaProgram.GetUniforms().SetByName("u_Source", 0);
        _mangaProgram.GetUniforms().SetByName("u_Depth", 2);
        _mangaProgram.GetUniforms().SetByName("u_Normal", 4);
        for (auto program : { &_aoProgram, &_temporalProgram }) {
            program->GetUniforms().SetByName("u_Source", 0);
            program->GetUniforms().SetByName("u_Depth", 2);
            program->GetUniforms().SetByName("u_Normal", 4);
        }
        _temporalProgram.GetUniforms().SetByName("u_History", 6);
        _bloomProgram.GetUniforms().SetByName("u_Base", 6);
        _bloomProgram.GetUniforms().SetByName("u_Bright", 7);
        _bloomProgram.GetUniforms().SetByName("u_Blur", 8);
        _bright.GetColorAttachment().SetUnit(7);
        _blur.GetColorAttachment().SetUnit(8);
        for (auto frame : { &_history[0], &_history[1] }) frame->GetColorAttachment().SetUnit(6);
        for (auto tex : { &_history[0].GetColorAttachment(), &_history[1].GetColorAttachment(),
                          &_mirror.GetColorAttachment(), &_bright.GetColorAttachment(), &_blur.GetColorAttachment() })
            tex->UpdateSampler({ .MinFilter=Engine::GL::FilterMode::Linear, .MagFilter=Engine::GL::FilterMode::Linear });
        _toonProgram.GetUniforms().SetByName("u_Depth", 2);
        _toonProgram.GetUniforms().SetByName("u_Source", 0);
        _monetProgram.GetUniforms().SetByName("u_Source", 0);
        _flow.GetColorAttachment().SetUnit(1);
        _wash.GetColorAttachment().SetUnit(2);
        for (auto * frame : { &_source, &_flow, &_wash })
            frame->GetColorAttachment().UpdateSampler({ .MinFilter=Engine::GL::FilterMode::Linear, .MagFilter=Engine::GL::FilterMode::Linear });
        _kuwaharaProgram.GetUniforms().SetByName("u_Source", 0);
        _kuwaharaProgram.GetUniforms().SetByName("u_Flow", 1);
        _monetProgram.GetUniforms().SetByName("u_Flow", 1);
        _monetProgram.GetUniforms().SetByName("u_Wash", 2);
        _flowProgram.GetUniforms().SetByName("u_Source", 0);
        _paintProgram.GetUniforms().SetByName("u_Source", 0);
        _paintProgram.GetUniforms().SetByName("u_Flow", 1);
        _surfaceProgram.GetUniforms().SetByName("u_DiffuseMap", 0);
        _surfaceProgram.GetUniforms().SetByName("u_ShadowMap", 3);
        _surfaceProgram.GetUniforms().SetByName("u_NormalMap", 9);
        _surfaceProgram.GetUniforms().SetByName("u_PBRMap", 10);
        _shadow.GetDepthStencilAttachment().SetUnit(3);
        _shadow.Resize({1024, 1024});
        SetScene(scene);
    }

    void CaseLandscape::SetScene(int index) {
        _scene = std::clamp(index, 0, int(std::size(Locations))-1);
        auto const & location = Locations[_scene];
        Engine::Scene land, water;
        if (_scene == 5) {
            land = Engine::LoadScene("assets/scenes/rivermeadow/landscape.yaml");
            water = Engine::LoadScene("assets/scenes/rivermeadow/river.yaml");
            _detailTypes.assign(land.Materials.size(),0);
        } else _detailTypes=BuildLocation(_scene, land, water);
        if (land.Models.empty()) throw std::runtime_error("Missing landscape");
        _land.ReplaceScene(land);
        _water.ReplaceScene(water);
        _triangles = 0;
        for (auto scene : {&land, &water})
            for (auto const & m : scene->Models) _triangles += m.Mesh.Indices.size()/3;
        _sun = glm::normalize(location.Sun);
        _fog = location.Fog;
        _time = 0;
        _shadowDirty = true;
        _lightMatrix = glm::ortho(-110.f,110.f,-110.f,110.f,1.f,300.f)
                     * glm::lookAt(_sun * 150.f, glm::vec3(0), glm::vec3(0,1,0));
        SetView(0);
        spdlog::info("{} loaded: {} triangles",location.Name,_triangles);
    }

    void CaseLandscape::SetView(int index) {
        _valid = false;
        _viewIndex = std::clamp(index, 0, 3);
        auto const & view = Locations[_scene].Views[_viewIndex];
        _land.Camera.Eye = view.Eye;
        _land.Camera.Target = view.Target;
        _land.Camera.Up = {0,1,0};
        _land.Camera.Fovy = 53;
        _land.Camera.ZNear = .15f;
        _land.Camera.ZFar = 650;
    }

    void CaseLandscape::OnSetupPropsUI() {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##Scene", Locations[_scene].Name)) {
            for (int i=0; i<int(std::size(Locations)); ++i)
                if (ImGui::Selectable(Locations[i].Name, i==_scene) && i!=_scene) SetScene(i);
            ImGui::EndCombo();
        }
        ImGui::Spacing();
        int style = int(_style);
        const char * names[] = { "Original", "Van Gogh", "Oil Painting", "Cartoon", "Manga NPR + PBR" };
        if (ImGui::Combo("Style", &style, names, IM_ARRAYSIZE(names))) SetStyle(Style(style));
        if (_style == Style::OilPainting) {
            if (ImGui::SliderFloat("Brush size", &_dabSize, .5f, 2.f, "%.2f")) _valid = false;
            if (ImGui::SliderFloat("Paint mix", &_monetMix, 0.f, 1.f, "%.2f")) _valid = false;
        } else if (_style == Style::Cartoon) {
            if (ImGui::SliderFloat("Outline", &_outline, 0.f, 1.f, "%.2f")) _valid = false;
            if (ImGui::SliderFloat("Toon mix", &_toonMix, 0.f, 1.f, "%.2f")) _valid = false;
        } else if (_style == Style::MangaPBR) {
            if (ImGui::SliderFloat("Shadow tone size", &_mangaToneSize, .55f, 1.8f, "%.2f")) _valid = false;
            if (ImGui::SliderFloat("Ink strength", &_mangaInk, 0.f, 1.5f, "%.2f")) _valid = false;
            if (ImGui::SliderFloat("PBR highlights", &_mangaSpecular, 0.f, 1.5f, "%.2f")) _valid = false;
            if (ImGui::SliderFloat("Hatching", &_mangaColor, 0.f, 1.f, "%.2f")) _valid = false;
            ImGui::TextWrapped("Black-and-white manga uses gray value bands, diagonal hatching and stable depth/normal linework. Temporal filtering is bypassed.");
        } else if (_style == Style::VanGogh) {
            if (ImGui::SliderFloat("Brush size", &_brushSize, .5f, 2.f, "%.2f")) _valid = false;
            if (ImGui::SliderFloat("Paint mix", &_strength, 0.f, 1.f, "%.2f")) _valid = false;
        }
        if (ImGui::CollapsingHeader("Lighting and motion", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Checkbox("Water reflections", &_reflection)) _valid = false;
            if (ImGui::Checkbox("Soft shadows", &_soft)) _valid = false;
            if (ImGui::Checkbox("Volume clouds", &_clouds)) _valid = false;
            if (ImGui::Checkbox("Temporal filter", &_temporal)) _valid = false;
            if (ImGui::SliderFloat("SSAO", &_ao, 0, 1)) _valid = false;
            if (ImGui::SliderFloat("Bloom", &_bloom, 0, 1)) _valid = false;
            if (_style == Style::VanGogh && ImGui::SliderFloat("Impasto", &_impasto, 0, 1)) _valid = false;
            if (_style == Style::Original && ImGui::SliderFloat("Exposure", &_exposure, .65f, 1.5f, "%.2f")) _valid = false;
        }
        ImGui::Spacing();
        ImGui::TextDisabled("CAMERA LOCATIONS");
        for (int i=0; i<4; ++i) if (ImGui::Button(Locations[_scene].Views[i].Name, {-1, 30})) SetView(i);
        ImGui::Spacing();
        ImGui::TextDisabled("EXPLORATION");
        ImGui::TextWrapped("Click the scene to focus.\nWASD  move | Q/E  down/up\nLeft drag  look | Shift  sprint\nWheel  field of view | R  reset\n1-4  camera locations");
        ImGui::SliderFloat("Move speed", &_speed, 3, 40, "%.0f");
        auto const eye = _land.Camera.Eye;
        ImGui::Text("Position: %.1f, %.1f, %.1f", eye.x, eye.y, eye.z);
        ImGui::Spacing();
        ImGui::TextDisabled("BASE ENVIRONMENT");
        if (ImGui::Checkbox("Sun shadows", &_shadows)) { _shadowDirty = true; _valid = false; }
        if (ImGui::Checkbox("Animate scene", &_animate)) _valid = false;
        if (ImGui::SliderFloat("Atmosphere", &_fog, .001f, .009f, "%.4f")) _valid = false;
        if (ImGui::Combo("Anti-aliasing", &_msaa, "None\0002x MSAA\0004x MSAA\0008x MSAA\0")) _valid = false;
        if (ImGui::Combo("Render scale", &_resolution, "100% (full)\00080% (balanced)\00060% (fast)\0")) _valid = false;
        ImGui::Spacing();
        ImGui::Text("Triangles: %zu", _triangles);
        ImGui::Text("Frame rate: %.0f FPS", ImGui::GetIO().Framerate);
        ImGui::TextWrapped("Models: Mint, Kenney and Quaternius (CC0). See gallery/SOURCES.md for credits.");
        ImGui::Spacing();
        if (_frame.GetSize().first > 0) Common::ImGuiHelper::SaveImage(_frame.GetColorAttachment(), _frame.GetSize(), true);
    }

    void CaseLandscape::RenderShadow() {
        gl_using(_shadow);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.f, 4.f);
        _shadowProgram.GetUniforms().SetByName("u_LightMatrix", _lightMatrix);
        _shadowProgram.GetUniforms().SetByName("u_Time", _time);
        _shadowProgram.GetUniforms().SetByName("u_Scene", _scene);
        for (auto const & model : _land.OpaqueModels) {
            _shadowProgram.GetUniforms().SetByName("u_Detail",_detailTypes.at(model.MaterialIndex));
            model.Mesh.Draw({ _shadowProgram.Use() });
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_DEPTH_TEST);
        _shadowDirty = false;
    }

    Common::CaseRenderResult CaseLandscape::OnRender(std::pair<std::uint32_t, std::uint32_t> desiredSize) {
        desiredSize.first = std::max(1u, desiredSize.first);
        desiredSize.second = std::max(1u, desiredSize.second);
        if (_animate) _time += std::min(Engine::GetDeltaTime(), .05f);
        // Animated shadow casters update at 15 Hz. The scene animation remains
        // full-rate, while this expensive all-caster pass is amortized.
        ++_shadowRefreshFrame;
        if (_shadows && (_shadowDirty || (_animate && (_scene==0 || _scene==4) && _shadowRefreshFrame % 4 == 0))) RenderShadow();
        // Interactive rendering uses the fixed 80% preset. Captures call
        // UseFullResolution() and intentionally switch to 100%.
        float const scale = _resolution == 0 ? 1.f : (_resolution == 1 ? .8f : .6f);
        std::pair<std::uint32_t,std::uint32_t> const renderSize {
            std::max(1u,std::uint32_t(desiredSize.first*scale)),
            std::max(1u,std::uint32_t(desiredSize.second*scale))
        };
        bool const paint = _style == Style::VanGogh && _strength > 0.f;
        bool const monet = _style == Style::OilPainting && _monetMix > 0.f;
        bool const toon = _style == Style::Cartoon && _toonMix > 0.f;
        bool const manga = _style == Style::MangaPBR;
        bool const styled = paint || monet || toon || manga;
        auto const & camera = _land.Camera;
        auto const projection = camera.GetProjectionMatrix(float(desiredSize.first) / desiredSize.second);
        glm::mat4 const vp = projection * camera.GetViewMatrix();
        // Rivermeadow has a raised river mesh. The generated scenes use y=0.
        float const level = _scene == 5 ? .1f : 0.f;
        bool const reflect = _reflection && !_water.OpaqueModels.empty() && camera.Eye.y > level;
        auto const mirrorVP = vp * glm::scale(glm::translate(glm::mat4(1), glm::vec3(0,2*level,0)), glm::vec3(1,-1,1));
        auto drawScene = [&](bool mirrored) {
            auto const matrix = mirrored ? mirrorVP : vp;
            auto eye = camera.Eye;
            if (mirrored) eye.y = 2*level-eye.y;
            _skyProgram.GetUniforms().SetByName("u_Clouds", int(_clouds || !styled));
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            glDisable(GL_DEPTH_TEST);
            _skyProgram.GetUniforms().SetByName("u_InverseVP", glm::inverse(matrix));
            _skyProgram.GetUniforms().SetByName("u_Eye", eye);
            _skyProgram.GetUniforms().SetByName("u_Sun", _sun);
            _skyProgram.GetUniforms().SetByName("u_Time", _time);
            _skyProgram.GetUniforms().SetByName("u_Exposure", _exposure);
            _skyProgram.GetUniforms().SetByName("u_Scene", _scene);
            _skyProgram.GetUniforms().SetByName("u_Paint", paint ? _strength : 0.f);
            _skyProgram.GetUniforms().SetByName("u_Toon", toon ? _toonMix : 0.f);
            _sky.Draw({ _skyProgram.Use() });
            glEnable(GL_DEPTH_TEST);
            auto & uniforms = _surfaceProgram.GetUniforms();
            uniforms.SetByName("u_Scene", _scene);
            uniforms.SetByName("u_Toon", toon ? _toonMix : 0.f);
            uniforms.SetByName("u_HybridPBR", int(manga));
            uniforms.SetByName("u_Realistic", int(!styled));
            uniforms.SetByName("u_NPRMix", manga ? 1.f : 0.f);
            uniforms.SetByName("u_PBRSpecular", manga ? _mangaSpecular : .65f);
            uniforms.SetByName("u_Monet", int(monet));
            uniforms.SetByName("u_VP", matrix);
            uniforms.SetByName("u_MirrorVP", mirrorVP);
            uniforms.SetByName("u_ClipBelow", mirrored ? level : -1.e6f);
            uniforms.SetByName("u_Reflect", int(reflect && !mirrored));
            uniforms.SetByName("u_Soft", int(styled && _soft));
            uniforms.SetByName("u_LightMatrix", _lightMatrix);
            uniforms.SetByName("u_Eye", eye);
            uniforms.SetByName("u_Sun", _sun);
            uniforms.SetByName("u_Time", _time);
            uniforms.SetByName("u_Fog", _fog);
            uniforms.SetByName("u_Exposure", _exposure);
            uniforms.SetByName("u_Shadows", int(_shadows));
            uniforms.SetByName("u_Water", 0);
            for (auto const & model : _land.OpaqueModels) {
                auto const & material = _land.Materials[model.MaterialIndex];
                uniforms.SetByName("u_Detail",_detailTypes.at(model.MaterialIndex));
                model.Mesh.Draw({ material.Albedo.Use(), material.MetaSpec.Use(), material.Normal.Use(), material.PBR.Use(),
                                 _shadow.GetDepthStencilAttachment().Use(), _surfaceProgram.Use() });
            }
            if (mirrored) {
                glDisable(GL_DEPTH_TEST);
                return;
            }
            auto const mirrorScope = _mirror.GetColorAttachment().Use();
            uniforms.SetByName("u_Detail",0);
            uniforms.SetByName("u_Water", 1);
            for (auto const & model : _water.OpaqueModels) {
                auto const & material = _water.Materials[model.MaterialIndex];
                model.Mesh.Draw({ material.Albedo.Use(), material.MetaSpec.Use(), material.Normal.Use(), material.PBR.Use(),
                                 _shadow.GetDepthStencilAttachment().Use(), _surfaceProgram.Use() });
            }
            glDisable(GL_DEPTH_TEST);
        };
        if (reflect) {
            _mirror.Resize({ (renderSize.first+1)/2, (renderSize.second+1)/2 });
            gl_using(_mirror);
            drawScene(true);
        }
        if (!styled) {
            _valid = false;
            _frame.Resize(renderSize, 1 << _msaa);
            gl_using(_frame);
            drawScene(false);
            return { .Fixed=false, .Flipped=true, .Image=_frame.GetColorAttachment(), .ImageSize=desiredSize };
        }
        _geometry.Resize(renderSize, 1 << _msaa);
        {
            gl_using(_geometry);
            // MSAA resolve changes draw buffers, so restore both outputs each frame.
            GLenum const buffers[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            glDrawBuffers(2, buffers);
            drawScene(false);
        }
        _source.Resize(renderSize);
        {
            gl_using(_source);
            auto & u = _aoProgram.GetUniforms();
            u.SetByName("u_InverseVP", glm::inverse(vp));
            u.SetByName("u_Scale", projection[1][1]);
            u.SetByName("u_Amount", _ao);
            _sky.Draw({ _geometry.GetColorAttachment().Use(), _geometry.GetColorAttachment<1>().Use(),
                        _geometry.GetDepthStencilAttachment().Use(), _aoProgram.Use() });
        }
        float const radius = (paint ? _brushSize : _dabSize) * renderSize.second / 900.f;
        if (paint || monet) {
            // Both painterly styles use the same half-resolution orientation field.
            _flow.Resize({ (renderSize.first+1)/2, (renderSize.second+1)/2 });
            gl_using(_flow);
            _flowProgram.GetUniforms().SetByName("u_Radius", radius);
            _flowProgram.GetUniforms().SetByName("u_Scene", _scene);
            _sky.Draw({ _source.GetColorAttachment().Use(), _flowProgram.Use() });
        }
        if (monet) {
            _wash.Resize(_flow.GetSize());
            gl_using(_wash);
            _kuwaharaProgram.GetUniforms().SetByName("u_Radius", radius);
            _sky.Draw({ _source.GetColorAttachment().Use(), _flow.GetColorAttachment().Use(), _kuwaharaProgram.Use() });
        }
        _styled.Resize(renderSize);
        {
            gl_using(_styled);
            if (paint) {
                _paintProgram.GetUniforms().SetByName("u_Radius", radius);
                _paintProgram.GetUniforms().SetByName("u_Impasto", _impasto);
                _paintProgram.GetUniforms().SetByName("u_Mix", _strength);
                _sky.Draw({ _source.GetColorAttachment().Use(), _flow.GetColorAttachment().Use(), _paintProgram.Use() });
            } else if (monet) {
                auto & u = _monetProgram.GetUniforms();
                u.SetByName("u_Size", radius);
                u.SetByName("u_Mix", _monetMix);
                u.SetByName("u_Night", int(_scene == 3));
                _sky.Draw({ _source.GetColorAttachment().Use(), _flow.GetColorAttachment().Use(),
                            _wash.GetColorAttachment().Use(), _monetProgram.Use() });
            } else if (manga) {
                auto & u = _mangaProgram.GetUniforms();
                u.SetByName("u_ToneSize", _mangaToneSize);
                u.SetByName("u_Ink", _mangaInk);
                u.SetByName("u_Color", _mangaColor);
                u.SetByName("u_Clip", glm::vec2(camera.ZNear, camera.ZFar));
                _sky.Draw({ _source.GetColorAttachment().Use(), _geometry.GetDepthStencilAttachment().Use(),
                            _geometry.GetColorAttachment<1>().Use(), _mangaProgram.Use() });
            } else {
                auto & u = _toonProgram.GetUniforms();
                u.SetByName("u_Outline", _outline * _toonMix);
                u.SetByName("u_Clip", glm::vec2(camera.ZNear, camera.ZFar));
                u.SetByName("u_Mix", _toonMix);
                _sky.Draw({ _source.GetColorAttachment().Use(), _geometry.GetDepthStencilAttachment().Use(), _geometry.GetColorAttachment<1>().Use(), _toonProgram.Use() });
            }
        }
        auto & history = _history[_ping];
        auto & current = _history[1-_ping];
        _valid = _valid && history.GetSize() == renderSize;
        history.Resize(renderSize);
        current.Resize(renderSize);
        {
            gl_using(current);
            auto & u = _temporalProgram.GetUniforms();
            u.SetByName("u_InverseVP", glm::inverse(vp));
            u.SetByName("u_PreviousVP", _previousVP);
            u.SetByName("u_EyeDelta", _previousEye-camera.Eye);
            u.SetByName("u_Times", glm::vec2(_time, _previousTime));
            u.SetByName("u_Valid", int(_valid && _temporal && !manga));
            _sky.Draw({ _styled.GetColorAttachment().Use(), history.GetColorAttachment().Use(),
                        _geometry.GetDepthStencilAttachment().Use(), _geometry.GetColorAttachment<1>().Use(),
                        _temporalProgram.Use() });
        }
        _previousVP = vp;
        _previousEye = camera.Eye;
        _previousTime = _time;
        _valid = true;
        _ping = 1-_ping;

        _frame.Resize(renderSize);
        auto & bloom = _bloomProgram.GetUniforms();
        float const bloomStrength = manga ? 0.f : _bloom;
        bloom.SetByName("u_Strength", bloomStrength);
        bloom.SetByName("u_Night", int(_scene==3));
        if (bloomStrength > 0) {
            _bright.Resize({ (renderSize.first+3)/4, (renderSize.second+3)/4 });
            _blur.Resize(_bright.GetSize());
            {
                gl_using(_bright);
                bloom.SetByName("u_Pass", 0);
                _sky.Draw({ current.GetColorAttachment().Use(), _bloomProgram.Use() });
            }
            {
                gl_using(_blur);
                bloom.SetByName("u_Pass", 1);
                _sky.Draw({ _bright.GetColorAttachment().Use(), _bloomProgram.Use() });
            }
        }
        {
            gl_using(_frame);
            bloom.SetByName("u_Pass", 2);
            _sky.Draw({ current.GetColorAttachment().Use(), _blur.GetColorAttachment().Use(), _bloomProgram.Use() });
        }
        return { .Fixed = false, .Flipped = true, .Image = _frame.GetColorAttachment(), .ImageSize = desiredSize };
    }

    void CaseLandscape::OnProcessInput(ImVec2 const &) {
        auto const & io = ImGui::GetIO();
        bool const focused = ImGui::IsItemFocused();
        bool const hovered = ImGui::IsItemHovered();
        if (!focused && !hovered) return;
        auto & camera = _land.Camera;
        glm::vec3 direction = glm::normalize(camera.Target - camera.Eye);
        if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) {
            float yaw = std::atan2(direction.x, -direction.z) + io.MouseDelta.x * .0035f;
            float pitch = std::asin(std::clamp(direction.y, -.99f, .99f)) - io.MouseDelta.y * .0035f;
            pitch = std::clamp(pitch, -1.45f, 1.45f);
            direction = { std::sin(yaw)*std::cos(pitch), std::sin(pitch), -std::cos(yaw)*std::cos(pitch) };
            camera.Target = camera.Eye + direction;
        }
        if (hovered) camera.Fovy = std::clamp(camera.Fovy - io.MouseWheel * 2.f, 25.f, 85.f);
        if (!focused || io.WantTextInput) return;
        if (ImGui::IsKeyPressed(ImGuiKey_R)) SetView(_viewIndex);
        for (int i=0; i<4; ++i) if (ImGui::IsKeyPressed(ImGuiKey(ImGuiKey_1+i))) SetView(i);
        glm::vec3 front = glm::normalize(glm::vec3(direction.x, 0, direction.z));
        glm::vec3 right = glm::cross(front, glm::vec3(0,1,0));
        glm::vec3 move(0);
        if (ImGui::IsKeyDown(ImGuiKey_W)) move += front;
        if (ImGui::IsKeyDown(ImGuiKey_S)) move -= front;
        if (ImGui::IsKeyDown(ImGuiKey_D)) move += right;
        if (ImGui::IsKeyDown(ImGuiKey_A)) move -= right;
        if (ImGui::IsKeyDown(ImGuiKey_E)) move.y += 1;
        if (ImGui::IsKeyDown(ImGuiKey_Q)) move.y -= 1;
        if (glm::length(move) > 0) {
            move = glm::normalize(move) * _speed * std::min(Engine::GetDeltaTime(), .05f) * (io.KeyShift ? 3.f : 1.f);
            glm::vec3 eye = camera.Eye + move;
            float const edge = _scene == 5 ? 112.f : 87.f;
            eye.x = std::clamp(eye.x, -edge, edge);
            eye.z = std::clamp(eye.z, -edge, edge);
            eye.y = std::clamp(eye.y, TerrainHeight(_scene, eye.x, eye.z) + 1.7f, 100.f);
            glm::vec3 const appliedMove = eye - camera.Eye;
            camera.Eye = eye;
            camera.Target += appliedMove;
        }
    }

    void CaseLandscape::SaveCapture(std::string const & path) {
        auto size = _frame.GetSize();
        std::vector<unsigned char> pixels(size.first * size.second * 3);
        {
            auto const textureScope = _frame.GetColorAttachment().Use();
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
            glPixelStorei(GL_PACK_ALIGNMENT, 4);
        }
        auto parent = std::filesystem::path(path).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        stbi_flip_vertically_on_write(true);
        if (!stbi_write_png(path.c_str(), size.first, size.second, 3, pixels.data(), size.first * 3))
            throw std::runtime_error("Could not save capture: " + path);
        spdlog::info("Saved scene capture: {} ({} x {})", path, size.first, size.second);
    }
}
