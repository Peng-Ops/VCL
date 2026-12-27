#include "Labs/6-NPRScene/CaseLandscape.h"
#include "Engine/app.h"
#include "Engine/loader.h"
#include "Locations.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <spdlog/spdlog.h>
#include <stb_image_write.h>
#include <stdexcept>

namespace VCX::Labs::NPRScene {
    // Pack two adjacent slices of the 3-D cloud field in RG. One filtered
    // lookup and a mix interpolate eight lattice points. B supplies the
    // independent water/terrain field. Use the same tile in both passes.
    static Engine::Texture2D<Engine::Formats::RGBA8> MakeNoiseTile() {
        constexpr int                             size = 256;
        Engine::Texture2D<Engine::Formats::RGBA8> tile(size, size);
        auto                                      hash = [](int x, int y) {
            auto p = glm::fract(glm::vec3(x, y, x) * .1031f);
            p += glm::dot(p, glm::vec3(p.y, p.z, p.x) + 33.33f);
            return glm::fract((p.x + p.y) * p.z);
        };
        for (int i = 0; i < size; ++i)
            for (int j = 0; j < size; ++j) {
                int   x = i - size / 2, y = j - size / 2;
                float wave    = glm::fract(std::sin(37.f * x + 113.f * y) * 4375.54f);
                tile.At(i, j) = glm::vec4(hash(x, y), hash((i + 37) % size - size / 2, (j + 17) % size - size / 2), wave, 1.f);
            }
        return tile;
    }

    CaseLandscape::CaseLandscape(int scene):
        _surfaceProgram({ Engine::GL::SharedShader("assets/shaders/lab6/landscape.vert"),
                          Engine::GL::SharedShader("assets/shaders/lab6/landscape.frag") }),
        _skyProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/sky.frag") }),
        _steamProgram({ Engine::GL::SharedShader("assets/shaders/lab6/steam.vert"),
                        Engine::GL::SharedShader("assets/shaders/lab6/steam.frag") }),
        _shadowProgram({ Engine::GL::SharedShader("assets/shaders/lab6/shadow.vert"),
                         Engine::GL::SharedShader("assets/shaders/lab6/shadow.frag") }),
        _sky(Engine::GL::VertexLayout().Add<glm::vec2>("position", Engine::GL::DrawFrequency::Static, 0)),
        _noise(
            MakeNoiseTile(),
            { .WrapU     = Engine::GL::WrapMode::Repeat,
              .WrapV     = Engine::GL::WrapMode::Repeat,
              .MinFilter = Engine::GL::FilterMode::Linear,
              .MagFilter = Engine::GL::FilterMode::Linear },
            11),
        _flowProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/flow.frag") }),
        _paintProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"),
                        Engine::GL::SharedShader("assets/shaders/lab6/vangogh.frag") }),
        _monetProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/monet.frag") }),
        _toonProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/toon.frag") }),
        _mangaProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/manga.frag") }),
        _kuwaharaProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"),
                           Engine::GL::SharedShader("assets/shaders/lab6/kuwahara.frag") }),
        _aoProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/ao.frag") }),
        _temporalProgram({ Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"),
                           Engine::GL::SharedShader("assets/shaders/lab6/temporal.frag") }),
        _bloomProgram(
            { Engine::GL::SharedShader("assets/shaders/lab6/sky.vert"), Engine::GL::SharedShader("assets/shaders/lab6/bloom.frag") }) {
        std::array<glm::vec2, 3> const triangle { glm::vec2(-1, -1), glm::vec2(3, -1), glm::vec2(-1, 3) };
        _sky.UpdateVertexBuffer("position", Engine::make_span_bytes<glm::vec2>(triangle));
        _frame.GetColorAttachment().UpdateSampler(
            { .MinFilter = Engine::GL::FilterMode::Linear, .MagFilter = Engine::GL::FilterMode::Linear });
        _geometry.GetDepthStencilAttachment().SetUnit(2);
        _geometry.GetColorAttachment<1>().SetUnit(4);
        _mirror.GetColorAttachment().SetUnit(5);
        _surfaceProgram.GetUniforms().SetByName("u_Mirror", 5);
        _surfaceProgram.GetUniforms().SetByName("u_Noise", 11);
        _skyProgram.GetUniforms().SetByName("u_Noise", 11);
        _steamProgram.GetUniforms().SetByName("u_Noise", 11);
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
        _bloomProgram.GetUniforms().SetByName("u_Bright", 7);
        _bloomProgram.GetUniforms().SetByName("u_Blur", 8);
        _bright.GetColorAttachment().SetUnit(7);
        _blur.GetColorAttachment().SetUnit(8);
        for (auto frame : { &_history[0], &_history[1] }) frame->GetColorAttachment().SetUnit(6);
        for (auto tex : { &_history[0].GetColorAttachment(), &_history[1].GetColorAttachment(), &_mirror.GetColorAttachment(),
                          &_bright.GetColorAttachment(), &_blur.GetColorAttachment() })
            tex->UpdateSampler({ .MinFilter = Engine::GL::FilterMode::Linear, .MagFilter = Engine::GL::FilterMode::Linear });
        _toonProgram.GetUniforms().SetByName("u_Depth", 2);
        _toonProgram.GetUniforms().SetByName("u_Source", 0);
        _monetProgram.GetUniforms().SetByName("u_Source", 0);
        _flow.GetColorAttachment().SetUnit(1);
        _wash.GetColorAttachment().SetUnit(2);
        for (auto * frame : { &_source, &_flow, &_wash })
            frame->GetColorAttachment().UpdateSampler(
                { .MinFilter = Engine::GL::FilterMode::Linear, .MagFilter = Engine::GL::FilterMode::Linear });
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
        _shadow.Resize({ 2048, 2048 });
        GLint maxSamples = 1;
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        while (_sampleOptions < 4 && (1 << _sampleOptions) <= maxSamples) ++_sampleOptions;
        SetScene(scene);
    }

    CaseLandscape::PreparedScene CaseLandscape::PrepareScene(int index) {
        // CPU work only. The worker never touches the live scene or GL context.
        PreparedScene data;
        data.DetailTypes = BuildLocation(index, data.Land, data.Water);
        if (data.Land.Models.empty()) throw std::runtime_error("Missing landscape");
        return data;
    }

    void CaseLandscape::SetScene(int index) {
        // Startup and batch captures require the selected view immediately.
        index = std::clamp(index, 0, int(std::size(Locations)) - 1);
        UploadScene(index, PrepareScene(index));
    }

    void CaseLandscape::UploadScene(int index, PreparedScene && data) {
        _scene                = index;
        auto const & location = Locations[_scene];
        _land.ReplaceScene(data.Land);
        _water.ReplaceScene(data.Water);
        _detailTypes = std::move(data.DetailTypes);
        _triangles   = 0;
        for (auto scene : { &data.Land, &data.Water })
            for (auto const & m : scene->Models) _triangles += m.Mesh.Indices.size() / 3;
        _sun         = glm::normalize(location.Sun);
        _fog         = location.Fog;
        _time        = 0;
        _shadowDirty = true;
        _lightMatrix =
            glm::ortho(-110.f, 110.f, -110.f, 110.f, 1.f, 300.f) * glm::lookAt(_sun * 150.f, glm::vec3(0), glm::vec3(0, 1, 0));
        SetView(0);
        spdlog::info("{} loaded: {} triangles in {} batches", location.Name, _triangles, _land.OpaqueModels.size());
    }

    void CaseLandscape::SetView(int index) {
        _valid              = false;
        _viewIndex          = std::clamp(index, 0, 3);
        auto const & view   = Locations[_scene].Views[_viewIndex];
        _land.Camera.Eye    = view.Eye;
        _land.Camera.Target = view.Target;
        _land.Camera.Up     = { 0, 1, 0 };
        _land.Camera.Fovy   = view.Fovy;
        _land.Camera.ZNear  = .15f;
        _land.Camera.ZFar   = 650;
    }

    void CaseLandscape::OnSetupPropsUI() {
        constexpr ImVec4 accent(.91f, .76f, .48f, 1.f);
        auto             section = [&](char const * name) {
            ImGui::Spacing();
            ImGui::TextColored(accent, "%s", name);
        };
        auto slider = [&](char const * label, float & value, float low = 0, float high = 1, char const * fmt = "%.2f") {
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .55f);
            if (ImGui::SliderFloat(label, &value, low, high, fmt)) _valid = false;
        };
        auto toggle = [&](char const * label, bool & value) {
            bool changed = ImGui::Checkbox(label, &value);
            if (changed) _valid = false;
            return changed;
        };

        ImGui::TextColored(accent, "SCENE   %02d / %02d", _scene + 1, int(std::size(Locations)));
        ImGui::BeginDisabled(_pending.valid());
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##Scene", Locations[_scene].Name)) {
            for (int i = 0; i < int(std::size(Locations)); ++i) {
                if (ImGui::Selectable(Locations[i].Name, i == _scene) && i != _scene) {
                    _requestedScene = i;
                    _loadError.clear();
                    _pending = std::async(std::launch::async, PrepareScene, i);
                }
                if (i == _scene) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (_pending.valid()) ImGui::TextColored(accent, "Loading %s...", Locations[_requestedScene].Name);
        if (! _loadError.empty()) ImGui::TextWrapped("%s", _loadError.c_str());

        section("CAMERA");
        float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * .5f;
        for (int i = 0; i < 4; i++) {
            if (i % 2) ImGui::SameLine();
            if (i == _viewIndex) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.18f, .39f, .35f, 1));
            bool clicked = ImGui::Button(Locations[_scene].Views[i].Name, { width, ImGui::GetFrameHeight() * 1.16f });
            if (i == _viewIndex) ImGui::PopStyleColor();
            if (clicked) SetView(i);
        }
        if (ImGui::Button(_animate ? "Pause" : "Play", { width, 0 })) ToggleAnimation();
        ImGui::SameLine();
        if (ImGui::Button("Reset view", { width, 0 })) SetView(_viewIndex);

        section("STYLE");
        int          style   = int(_style);
        const char * names[] = { "Original", "Van Gogh", "Oil Painting", "Cartoon", "Manga NPR + PBR" };
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##Style", &style, names, IM_ARRAYSIZE(names))) SetStyle(Style(style));
        switch (_style) {
        case Style::Original: slider("Exposure", _exposure, .65f, 1.5f); break;
        case Style::OilPainting:
            slider("Brush size", _dabSize, .5f, 2.f);
            slider("Paint mix", _monetMix);
            break;
        case Style::Cartoon:
            slider("Outline", _outline);
            slider("Toon mix", _toonMix);
            break;
        case Style::MangaPBR:
            slider("Tone scale", _mangaToneSize, .55f, 1.8f);
            slider("Ink strength", _mangaInk, 0, 1.5f);
            slider("Highlights", _mangaSpecular, 0, 1.5f);
            slider("Hatching", _hatching);
            break;
        case Style::VanGogh:
            slider("Brush size", _brushSize, .5f, 2.f);
            slider("Paint mix", _strength);
            slider("Impasto", _impasto);
            break;
        }
        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Light and atmosphere", ImGuiTreeNodeFlags_DefaultOpen)) {
            slider("Mist", _fog, .001f, .009f, "%.4f");
            slider("SSAO", _ao);
            if (_style != Style::MangaPBR) slider("Bloom", _bloom);
            if (! _water.OpaqueModels.empty()) toggle("Water reflections", _reflection);
            toggle("Volumetric clouds", _clouds);
            if (toggle("Sun shadows", _shadows)) _shadowDirty = true;
            if (_shadows) toggle("Soft shadows", _soft);
        }
        if (ImGui::CollapsingHeader("Render settings")) {
            if (_style != Style::MangaPBR) toggle("Temporal filter", _temporal);
            const char * modes[] = { "Off", "2x", "4x", "8x" };
            ImGui::SetNextItemWidth(width);
            if (ImGui::Combo("MSAA", &_msaa, modes, _sampleOptions)) _valid = false;
            ImGui::SetNextItemWidth(width);
            if (ImGui::Combo(
                    "Resolution", &_resolution,
                    "100%\0"
                    "80%\0"
                    "60%\0"))
                _valid = false;
            ImGui::TextDisabled("%zu triangles", _triangles);
            auto size = _frame.GetSize();
            ImGui::TextDisabled("%u x %u pixels", size.first, size.second);
        }
        if (ImGui::CollapsingHeader("Navigation")) {
            slider("Move speed", _speed, 3, 40, "%.0f");
            ImGui::TextWrapped("Click to focus. Drag with the left mouse button to look around.");
            ImGui::TextDisabled(
                "WASD    Move\nQ / E   Down / up\nShift   Sprint\nWheel   Zoom\n1 - 4   Camera presets\nR       Reset view\nSpace   Pause or play\nF1      Toggle sidebar");
        }
        section("EXPORT");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##export", "captures/landscape.png", _exportPath, IM_ARRAYSIZE(_exportPath)))
            _exportMessage.clear();
        if (ImGui::Button("Save PNG", { -1, 0 })) _saveRequested = true;
        if (! _exportMessage.empty()) ImGui::TextWrapped("%s", _exportMessage.c_str());
    }

    static std::string DisplayPath(std::filesystem::path const & file) {
        auto utf8 = file.u8string();
        return { utf8.begin(), utf8.end() };
    }

    void CaseLandscape::ExportFrame() {
        _saveRequested = false;
        try {
            std::string_view      input(_exportPath);
            std::filesystem::path file(std::u8string(input.begin(), input.end()));
            if (file.empty()) file = "captures/landscape.png";
            if (! file.has_extension()) file.replace_extension(".png");
            if (file.extension() != ".png" && file.extension() != ".PNG") throw std::runtime_error("Choose a PNG filename.");
            auto target = file;
            for (int i = 2; std::filesystem::exists(target); ++i) {
                target = file.parent_path() / file.stem();
                target += "-" + std::to_string(i) + ".png";
            }
            SaveCapture(target);
            _exportMessage = "Saved " + DisplayPath(target);
        } catch (std::exception const & e) { _exportMessage = e.what(); }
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
            int type = _detailTypes.at(model.MaterialIndex);
            if (type == 8 || type == 11 || type == 10) continue; // ridges and fine, moving vegetation
            _shadowProgram.GetUniforms().SetByName("u_Detail", type);
            model.Mesh.Draw({ _shadowProgram.Use() });
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_DEPTH_TEST);
        _shadowDirty = false;
        _shadowTime  = _time;
    }

    Common::CaseRenderResult CaseLandscape::OnRender(std::pair<std::uint32_t, std::uint32_t> desiredSize) {
        if (_pending.valid() && _pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            // Keep displaying the previous location if a model or texture is missing.
            try {
                UploadScene(_requestedScene, _pending.get());
            } catch (std::exception const & e) {
                _loadError = e.what();
                spdlog::error("Scene change failed: {}", _loadError);
            }
        }
        desiredSize.first  = std::max(1u, desiredSize.first);
        desiredSize.second = std::max(1u, desiredSize.second);
        if (_animate) _time += std::min(Engine::GetDeltaTime(), .05f);
        // Update moving casters on a clock rather than tying the refresh
        // interval to the display frame rate. Pausing forces a final sync.
        float const rate = (_scene == 0 || _scene == 4) ? 24.f : (_scene == 2 ? 6.f : 0.f);
        if (_shadows && (_shadowDirty || (rate > 0 && (_time - _shadowTime) * rate >= 1.f))) RenderShadow();
        float const                                   scale = _resolution == 0 ? 1.f : (_resolution == 1 ? .8f : .6f);
        std::pair<std::uint32_t, std::uint32_t> const renderSize { std::max(1u, std::uint32_t(desiredSize.first * scale)),
                                                                   std::max(1u, std::uint32_t(desiredSize.second * scale)) };
        bool const                                    paint  = _style == Style::VanGogh && _strength > 0.f;
        bool const                                    monet  = _style == Style::OilPainting && _monetMix > 0.f;
        bool const                                    toon   = _style == Style::Cartoon && _toonMix > 0.f;
        bool const                                    manga  = _style == Style::MangaPBR;
        bool const                                    styled = paint || monet || toon || manga;
        auto const &                                  camera = _land.Camera;
        auto const      projection = camera.GetProjectionMatrix(float(desiredSize.first) / desiredSize.second);
        glm::mat4 const vp         = projection * camera.GetViewMatrix();
        auto            result     = [&]() -> Common::CaseRenderResult {
            if (_saveRequested) ExportFrame();
            return { .Fixed = false, .Flipped = true, .Image = _frame.GetColorAttachment(), .ImageSize = desiredSize };
        };
        // The UI remains responsive while paused. Re-render only on changes,
        // including a camera move, a setting edit or a framebuffer resize.
        if (! _animate && _valid && _previousVP == vp && _frame.GetSize() == renderSize) return result();
        // Rivermeadow has a raised river mesh. The generated scenes use y=0.
        float const level     = _scene == 5 ? .1f : 0.f;
        bool const  reflect   = _reflection && ! _water.OpaqueModels.empty() && camera.Eye.y > level;
        auto const  mirrorVP  = vp * glm::scale(glm::translate(glm::mat4(1), glm::vec3(0, 2 * level, 0)), glm::vec3(1, -1, 1));
        auto        drawScene = [&](bool mirrored) {
            auto const matrix = mirrored ? mirrorVP : vp;
            auto       eye    = camera.Eye;
            if (mirrored) eye.y = 2 * level - eye.y;
            _skyProgram.GetUniforms().SetByName("u_Clouds", int(_clouds));
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            glEnable(GL_DEPTH_TEST);
            _skyProgram.GetUniforms().SetByName("u_InverseVP", glm::inverse(matrix));
            _skyProgram.GetUniforms().SetByName("u_Eye", eye);
            _skyProgram.GetUniforms().SetByName("u_Sun", _sun);
            _skyProgram.GetUniforms().SetByName("u_Time", _time);
            _skyProgram.GetUniforms().SetByName("u_Exposure", styled ? 1.f : _exposure);
            _skyProgram.GetUniforms().SetByName("u_Scene", _scene);
            _skyProgram.GetUniforms().SetByName("u_Paint", paint ? _strength : 0.f);
            _skyProgram.GetUniforms().SetByName("u_Toon", toon ? _toonMix : 0.f);
            // The sky triangle sits at the far plane. Drawing it last lets
            // early depth testing eliminate cloud marching under opaque pixels.
            auto drawSky = [&] {
                glDepthFunc(GL_LEQUAL);
                glDepthMask(GL_FALSE);
                _sky.Draw({ _skyProgram.Use() });
                if (_scene == 4) {
                    // Depth-test against terrain and the train. Keep normal,
                    // motion and water coverage data intact for later passes.
                    glEnable(GL_BLEND);
                    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
                    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                    auto & steam = _steamProgram.GetUniforms();
                    steam.SetByName("u_VP", matrix);
                    steam.SetByName("u_Time", _time);
                    steam.SetByName("u_Scale", glm::vec2(projection[0][0], projection[1][1]));
                    _sky.Draw({ _steamProgram.Use() }, 3, 0, 32);
                    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                    glDisable(GL_BLEND);
                }
                glDepthMask(GL_TRUE);
                glDepthFunc(GL_LESS);
                glDisable(GL_DEPTH_TEST);
            };
            auto & uniforms = _surfaceProgram.GetUniforms();
            uniforms.SetByName("u_Scene", _scene);
            uniforms.SetByName("u_Toon", toon ? _toonMix : 0.f);
            uniforms.SetByName("u_HybridPBR", int(manga));
            uniforms.SetByName("u_Realistic", int(! styled));
            uniforms.SetByName("u_PBRSpecular", manga ? _mangaSpecular : .65f);
            uniforms.SetByName("u_Monet", int(monet));
            uniforms.SetByName("u_VP", matrix);
            uniforms.SetByName("u_MirrorVP", mirrorVP);
            uniforms.SetByName("u_ClipBelow", mirrored ? level : -1.e6f);
            uniforms.SetByName("u_Reflect", int(reflect && ! mirrored));
            uniforms.SetByName("u_Soft", int(_soft));
            uniforms.SetByName("u_LightMatrix", _lightMatrix);
            uniforms.SetByName("u_Eye", eye);
            uniforms.SetByName("u_Sun", _sun);
            uniforms.SetByName("u_Time", _time);
            uniforms.SetByName("u_Fog", _fog);
            uniforms.SetByName("u_Exposure", _exposure);
            uniforms.SetByName("u_Shadows", int(_shadows));
            uniforms.SetByName("u_Water", 0);
            auto const noiseScope   = _noise.Use();
            auto const shadowScope  = _shadow.GetDepthStencilAttachment().Use();
            int        previousType = -1;
            for (auto const & model : _land.OpaqueModels) {
                int type = _detailTypes.at(model.MaterialIndex);
                if (mirrored && (type == 10 || type == 11)) continue;
                auto const & material = _land.Materials[model.MaterialIndex];
                if (type != previousType) {
                    uniforms.SetByName("u_Detail", type);
                    previousType = type;
                }
                if (type > 0 && type <= 6) {
                    model.Mesh.Draw({ material.Albedo.Use(), material.Normal.Use(), material.PBR.Use(), _surfaceProgram.Use() });
                } else if (type == 12) {
                    model.Mesh.Draw({ _surfaceProgram.Use() });
                } else {
                    model.Mesh.Draw({ material.Albedo.Use(), _surfaceProgram.Use() });
                }
            }
            if (mirrored) {
                drawSky();
                return;
            }
            auto const mirrorScope = _mirror.GetColorAttachment().Use();
            uniforms.SetByName("u_Detail", 0);
            uniforms.SetByName("u_Water", 1);
            for (auto const & model : _water.OpaqueModels) {
                auto const & material = _water.Materials[model.MaterialIndex];
                model.Mesh.Draw({ material.Albedo.Use(), _surfaceProgram.Use() });
            }
            drawSky();
        };
        if (reflect) {
            _mirror.Resize({ (renderSize.first + 1) / 2, (renderSize.second + 1) / 2 });
            gl_using(_mirror);
            drawScene(true);
        }
        // The full-resolution geometry pass also feeds AO in Original mode.
        // Nothing downstream needs multisampled attachments or a depth buffer.
        _geometry.Resize(renderSize, 1 << _msaa);
        {
            gl_using(_geometry);
            GLenum const buffers[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            glDrawBuffers(2, buffers);
            drawScene(false);
        }
        bool const  historyEnabled = _temporal && ! manga && _animate;
        float const bloomStrength  = manga ? 0.f : _bloom;
        bool const  composite      = historyEnabled || bloomStrength > 0;
        _frame.Resize(renderSize);
        auto * source = &_geometry.GetColorAttachment();
        if (_ao > 0 || (! styled && ! composite)) {
            auto & target = (styled || composite) ? _source : _frame;
            target.Resize(renderSize);
            gl_using(target);
            auto & u = _aoProgram.GetUniforms();
            u.SetByName("u_InverseVP", glm::inverse(vp));
            u.SetByName("u_Scale", projection[1][1]);
            u.SetByName("u_Amount", _ao);
            _sky.Draw({ source->Use(), _geometry.GetColorAttachment<1>().Use(), _geometry.GetDepthStencilAttachment().Use(),
                        _aoProgram.Use() });
            source = &target.GetColorAttachment();
        }
        float const radius = (paint ? _brushSize : _dabSize) * renderSize.second / 900.f;
        if (paint || monet) {
            // Both painterly styles use the same half-resolution orientation field.
            _flow.Resize({ (renderSize.first + 1) / 2, (renderSize.second + 1) / 2 });
            gl_using(_flow);
            _flowProgram.GetUniforms().SetByName("u_Radius", radius);
            _flowProgram.GetUniforms().SetByName("u_Scene", _scene);
            _sky.Draw({ source->Use(), _flowProgram.Use() });
        }
        if (monet) {
            _wash.Resize(_flow.GetSize());
            gl_using(_wash);
            _kuwaharaProgram.GetUniforms().SetByName("u_Radius", radius);
            _sky.Draw({ source->Use(), _flow.GetColorAttachment().Use(), _kuwaharaProgram.Use() });
        }
        if (styled) {
            auto & target = composite ? _styled : _frame;
            target.Resize(renderSize);
            gl_using(target);
            if (paint) {
                _paintProgram.GetUniforms().SetByName("u_Radius", radius);
                _paintProgram.GetUniforms().SetByName("u_Impasto", _impasto);
                _paintProgram.GetUniforms().SetByName("u_Mix", _strength);
                _sky.Draw({ source->Use(), _flow.GetColorAttachment().Use(), _paintProgram.Use() });
            } else if (monet) {
                auto & u = _monetProgram.GetUniforms();
                u.SetByName("u_Size", radius);
                u.SetByName("u_Mix", _monetMix);
                u.SetByName("u_Night", int(_scene == 3));
                _sky.Draw({ source->Use(), _flow.GetColorAttachment().Use(), _wash.GetColorAttachment().Use(), _monetProgram.Use() });
            } else if (manga) {
                auto & u = _mangaProgram.GetUniforms();
                u.SetByName("u_ToneSize", _mangaToneSize);
                u.SetByName("u_Ink", _mangaInk);
                u.SetByName("u_Hatching", _hatching);
                u.SetByName("u_Clip", glm::vec2(camera.ZNear, camera.ZFar));
                _sky.Draw({ source->Use(), _geometry.GetDepthStencilAttachment().Use(), _geometry.GetColorAttachment<1>().Use(),
                            _mangaProgram.Use() });
            } else {
                auto & u = _toonProgram.GetUniforms();
                u.SetByName("u_Outline", _outline * _toonMix);
                u.SetByName("u_Clip", glm::vec2(camera.ZNear, camera.ZFar));
                u.SetByName("u_Mix", _toonMix);
                _sky.Draw({ source->Use(), _geometry.GetDepthStencilAttachment().Use(), _geometry.GetColorAttachment<1>().Use(),
                            _toonProgram.Use() });
            }
            source = &target.GetColorAttachment();
        }
        if (historyEnabled) {
            auto & history = _history[_ping];
            auto & current = _history[1 - _ping];
            _valid         = _valid && history.GetSize() == renderSize;
            history.Resize(renderSize);
            current.Resize(renderSize);
            gl_using(current);
            auto & u = _temporalProgram.GetUniforms();
            u.SetByName("u_InverseVP", glm::inverse(vp));
            u.SetByName("u_PreviousVP", _previousVP);
            u.SetByName("u_EyeDelta", _previousEye - camera.Eye);
            u.SetByName("u_Times", glm::vec2(_time, _previousTime));
            u.SetByName("u_Valid", int(_valid));
            _sky.Draw({ source->Use(), history.GetColorAttachment().Use(), _geometry.GetDepthStencilAttachment().Use(),
                        _geometry.GetColorAttachment<1>().Use(), _temporalProgram.Use() });
            _previousEye  = camera.Eye;
            _previousTime = _time;
            _ping         = 1 - _ping;
            source        = &current.GetColorAttachment();
        }
        _previousVP = vp;
        _valid      = ! _still;
        if (composite) {
            // The history texture uses unit 6 and carries depth in alpha.
            // Composite it even with zero bloom to restore opaque output.
            auto & bloom = _bloomProgram.GetUniforms();
            bloom.SetByName("u_Base", historyEnabled ? 6 : 0);
            bloom.SetByName("u_Strength", bloomStrength);
            bloom.SetByName("u_Night", int(_scene == 3));
            if (bloomStrength > 0) {
                _bright.Resize({ (renderSize.first + 3) / 4, (renderSize.second + 3) / 4 });
                _blur.Resize(_bright.GetSize());
                {
                    gl_using(_bright);
                    bloom.SetByName("u_Pass", 0);
                    _sky.Draw({ source->Use(), _bloomProgram.Use() });
                }
                {
                    gl_using(_blur);
                    bloom.SetByName("u_Pass", 1);
                    _sky.Draw({ _bright.GetColorAttachment().Use(), _bloomProgram.Use() });
                }
            }
            gl_using(_frame);
            bloom.SetByName("u_Pass", 2);
            _sky.Draw({ source->Use(), _blur.GetColorAttachment().Use(), _bloomProgram.Use() });
        }
        return result();
    }

    void CaseLandscape::ToggleAnimation() {
        _animate     = ! _animate;
        _shadowDirty = true;
        _valid       = false;
    }

    void CaseLandscape::OnProcessInput(ImVec2 const &) {
        auto const & io = ImGui::GetIO();
        // Shortcuts remain usable after picking a scene or hiding the sidebar.
        // Never consume keystrokes intended for the filename or a combo box.
        if (io.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) return;
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) ToggleAnimation();
        if (ImGui::IsKeyPressed(ImGuiKey_R, false)) SetView(_viewIndex);
        for (int i = 0; i < 4; ++i)
            if (ImGui::IsKeyPressed(ImGuiKey(ImGuiKey_1 + i), false)) SetView(i);
        bool const focused = ImGui::IsItemFocused();
        bool const hovered = ImGui::IsItemHovered();
        if (! focused && ! hovered) return;
        auto &    camera    = _land.Camera;
        glm::vec3 direction = glm::normalize(camera.Target - camera.Eye);
        if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) {
            float yaw     = std::atan2(direction.x, -direction.z) + io.MouseDelta.x * .0035f;
            float pitch   = std::asin(std::clamp(direction.y, -.99f, .99f)) - io.MouseDelta.y * .0035f;
            pitch         = std::clamp(pitch, -1.45f, 1.45f);
            direction     = { std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch) };
            camera.Target = camera.Eye + direction;
        }
        if (hovered) camera.Fovy = std::clamp(camera.Fovy - io.MouseWheel * 2.f, 25.f, 85.f);
        if (! focused) return;
        glm::vec3 front = glm::normalize(glm::vec3(direction.x, 0, direction.z));
        glm::vec3 right = glm::cross(front, glm::vec3(0, 1, 0));
        glm::vec3 move(0);
        if (ImGui::IsKeyDown(ImGuiKey_W)) move += front;
        if (ImGui::IsKeyDown(ImGuiKey_S)) move -= front;
        if (ImGui::IsKeyDown(ImGuiKey_D)) move += right;
        if (ImGui::IsKeyDown(ImGuiKey_A)) move -= right;
        if (ImGui::IsKeyDown(ImGuiKey_E)) move.y += 1;
        if (ImGui::IsKeyDown(ImGuiKey_Q)) move.y -= 1;
        if (glm::length(move) > 0) {
            move             = glm::normalize(move) * _speed * std::min(Engine::GetDeltaTime(), .05f) * (io.KeyShift ? 3.f : 1.f);
            glm::vec3   eye  = camera.Eye + move;
            float const edge = _scene == 5 ? 112.f : 87.f;
            eye.x            = std::clamp(eye.x, -edge, edge);
            eye.z            = std::clamp(eye.z, -edge, edge);
            eye.y            = std::clamp(eye.y, NavigationFloor(_scene, eye.x, eye.z, camera.Eye.y) + 1.7f, 100.f);
            glm::vec3 const appliedMove = eye - camera.Eye;
            camera.Eye                  = eye;
            camera.Target += appliedMove;
        }
    }

    void CaseLandscape::SaveCapture(std::filesystem::path const & path) {
        auto                       size = _frame.GetSize();
        std::vector<unsigned char> pixels(size.first * size.second * 3);
        {
            auto const textureScope = _frame.GetColorAttachment().Use();
            GLint      alignment;
            glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
            glPixelStorei(GL_PACK_ALIGNMENT, alignment);
            if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Could not read the rendered image.");
        }
        auto parent = path.parent_path();
        if (! parent.empty()) std::filesystem::create_directories(parent);
        // std::ofstream opens the native path. stb's narrow filename API can
        // lose characters outside the Windows system code page.
        std::ofstream file(path, std::ios::binary);
        auto          write = [](void * stream, void * data, int bytes) {
            static_cast<std::ofstream *>(stream)->write(static_cast<char const *>(data), bytes);
        };
        stbi_flip_vertically_on_write(true);
        bool ok = file && stbi_write_png_to_func(write, &file, size.first, size.second, 3, pixels.data(), size.first * 3);
        stbi_flip_vertically_on_write(false);
        file.close();
        if (! ok || ! file) throw std::runtime_error("Could not save capture: " + DisplayPath(path));
        spdlog::info("Saved scene capture: {} ({} x {})", DisplayPath(path), size.first, size.second);
    }
} // namespace VCX::Labs::NPRScene
