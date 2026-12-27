#include "Labs/6-NPRScene/App.h"
#include "Locations.h"
#include <GLFW/glfw3.h>

namespace VCX::Labs::NPRScene {
    App::App() : _ui(Common::UIOptions { .SideWindowWidth = 290, .ExplorerHeightFraction = .12f }) {
        if (!GalleryPath.empty()) {
            if (InitialScene != 0) _landscape.SetScene(0);
            _landscape.UseFullResolution();
        } else _landscape.SetView(InitialView);
        if (!CapturePath.empty()) _landscape.UseFullResolution();
        bool const exporting = !CapturePath.empty() || !GalleryPath.empty();
        _landscape.SetStyle(exporting && !ExplicitStyle ? Style::Original : InitialStyle);
    }

    void App::OnFrame() {
        _ui.Setup(_cases, _caseId);
        if (!GalleryPath.empty()) {
            // Exercise the same scene replacement path as the interactive selector.
            int index = _frames++;
            _landscape.SaveCapture(GalleryPath + "/scene" + std::to_string(index/4+1)
                                   + "-view" + std::to_string(index%4+1) + ".png");
            if (_frames == 4 * int(std::size(Locations))) {
                glfwSetWindowShouldClose(glfwGetCurrentWindow(), GLFW_TRUE);
            } else if (_frames % 4 == 0) {
                _landscape.SetScene(_frames/4);
            } else _landscape.SetView(_frames%4);
            return;
        }
        if (++_frames == 12 && !CapturePath.empty()) {
            _landscape.SaveCapture(CapturePath);
            glfwSetWindowShouldClose(glfwGetCurrentWindow(), GLFW_TRUE);
        }
    }
}
