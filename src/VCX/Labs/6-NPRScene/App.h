#pragma once

#include "Engine/app.h"
#include "Labs/6-NPRScene/CaseLandscape.h"
#include "Labs/Common/UI.h"
#include <filesystem>

namespace VCX::Labs::NPRScene {
    struct LaunchOptions {
        int                           Scene = 0, View = 0;
        bool                          SingleScene = false, SingleView = false;
        Style                         Mode = Style::VanGogh;
        std::filesystem::path         CapturePath, GalleryPath;
        std::pair<unsigned, unsigned> Size { 1600, 1000 };
        float                         Time            = 0;
        int                           BenchmarkFrames = 0;
        int                           Msaa            = 0;
        bool                          Batch() const { return ! CapturePath.empty() || ! GalleryPath.empty() || BenchmarkFrames > 0; }
    };

    class App : public Engine::IApp {
    public:
        inline static LaunchOptions Options;
        App();
        void OnFrame() override;

    private:
        Common::UI                                         _ui;
        CaseLandscape                                      _landscape { Options.Scene };
        std::size_t                                        _caseId = 0;
        int                                                _frame  = 0;
        double                                             _start  = 0;
        std::vector<std::reference_wrapper<Common::ICase>> _cases { _landscape };
    };
} // namespace VCX::Labs::NPRScene
