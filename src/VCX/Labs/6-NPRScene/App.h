#pragma once

#include <string>
#include "Engine/app.h"
#include "Labs/Common/UI.h"
#include "Labs/6-NPRScene/CaseLandscape.h"

namespace VCX::Labs::NPRScene {
    class App : public Engine::IApp {
    public:
        inline static std::string CapturePath, GalleryPath;
        inline static Style InitialStyle = Style::VanGogh;
        inline static bool ExplicitStyle = false;
        inline static int InitialScene = 0;
        inline static int InitialView = 0;
        App();
        void OnFrame() override;

    private:
        Common::UI _ui;
        CaseLandscape _landscape { InitialScene };
        std::size_t _caseId = 0;
        int _frames = 0;
        std::vector<std::reference_wrapper<Common::ICase>> _cases { _landscape };
    };
}
