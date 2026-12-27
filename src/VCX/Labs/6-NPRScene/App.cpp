#include "Labs/6-NPRScene/App.h"
#include "Locations.h"
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>
#include <stdexcept>

namespace VCX::Labs::NPRScene {
    App::App(): _ui(Common::UIOptions { .SideWindowWidth = 316, .ExplorerHeightFraction = 0 }) {
        ImGuiStyle & ui                  = ImGui::GetStyle();
        ui.Colors[ImGuiCol_WindowBg]     = ImVec4(.072f, .105f, .112f, 1);
        ui.Colors[ImGuiCol_Text]         = ImVec4(.92f, .94f, .92f, 1);
        ui.Colors[ImGuiCol_TextDisabled] = ImVec4(.55f, .65f, .64f, 1);
        ui.Colors[ImGuiCol_Button] = ui.Colors[ImGuiCol_FrameBg] = ImVec4(.13f, .19f, .20f, 1);
        ui.Colors[ImGuiCol_Header]                               = ImVec4(.13f, .22f, .22f, 1);
        ui.Colors[ImGuiCol_FrameBgHovered] = ui.Colors[ImGuiCol_ButtonHovered] = ui.Colors[ImGuiCol_HeaderHovered] =
            ImVec4(.20f, .35f, .34f, 1);
        ui.Colors[ImGuiCol_CheckMark] = ui.Colors[ImGuiCol_SliderGrab] = ImVec4(.87f, .73f, .45f, 1);
        ui.Colors[ImGuiCol_SliderGrabActive]                           = ImVec4(1.f, .84f, .48f, 1);
        _landscape.SetView(Options.View);
        _landscape.SetStyle(Options.Mode);
        GLint maxSamples = 1;
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        if ((1 << Options.Msaa) > maxSamples) throw std::runtime_error("Requested MSAA level unavailable");
        _landscape.SetMsaa(Options.Msaa);
    }

    void App::OnFrame() {
        if (! Options.Batch()) {
            _ui.Setup(_cases, _caseId);
            return;
        }
        // Bypass the sidebar and OS display scaling. A given view and time
        // must render identically in a single capture and a gallery.
        if (Options.BenchmarkFrames) {
            constexpr int warmup = 12;
            if (_frame == warmup) {
                glFinish();
                _start = glfwGetTime();
            }
            _landscape.OnRender(Options.Size);
            if (++_frame < warmup + Options.BenchmarkFrames) return;
            glFinish();
            double ms = (glfwGetTime() - _start) * 1000 / Options.BenchmarkFrames;
            if (GLenum error = glGetError(); error != GL_NO_ERROR)
                throw std::runtime_error("OpenGL error during benchmark: " + std::to_string(error));
            spdlog::info(
                "Scene {} view {} | {}x{} | {} frames | {:.3f} ms/frame | {:.1f} FPS", Options.Scene + 1, Options.View + 1,
                Options.Size.first, Options.Size.second, Options.BenchmarkFrames, ms, 1000 / ms);
        } else {
            _landscape.SetStillTime(Options.Time);
            _landscape.OnRender(Options.Size);
            if (GLenum error = glGetError(); error != GL_NO_ERROR)
                throw std::runtime_error("OpenGL error during capture: " + std::to_string(error));
            if (Options.GalleryPath.empty()) {
                _landscape.SaveCapture(Options.CapturePath);
            } else {
                constexpr int views    = int(std::size(Locations[0].Views));
                int           cols     = Options.SingleView ? 1 : views;
                int           rows     = Options.SingleScene ? 1 : int(std::size(Locations));
                std::string   filename = "scene" + std::to_string(Options.Scene + _frame / cols + 1) + "-view"
                    + std::to_string(Options.View + _frame % cols + 1) + ".png";
                _landscape.SaveCapture(Options.GalleryPath / filename);
                if (++_frame < rows * cols) {
                    if (_frame % cols == 0) _landscape.SetScene(Options.Scene + _frame / cols);
                    _landscape.SetView(Options.View + _frame % cols);
                    return;
                }
            }
        }
        glfwSetWindowShouldClose(glfwGetCurrentWindow(), GLFW_TRUE);
    }
} // namespace VCX::Labs::NPRScene
