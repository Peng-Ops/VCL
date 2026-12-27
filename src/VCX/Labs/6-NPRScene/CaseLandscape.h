#pragma once

#include "Engine/GL/Frame.hpp"
#include "Engine/GL/Program.h"
#include "Labs/3-Rendering/SceneObject.h"
#include "Labs/Common/ICase.h"
#include <filesystem>
#include <future>
#include <string>

namespace VCX::Labs::NPRScene {
    enum class Style { Original, VanGogh, OilPainting, Cartoon, MangaPBR };

    class CaseLandscape : public Common::ICase {
    public:
        explicit CaseLandscape(int scene = 0);
        void                     SetScene(int index);
        std::string_view const   GetName() override { return "Landscape Gallery"; }
        void                     OnSetupPropsUI() override;
        Common::CaseRenderResult OnRender(std::pair<std::uint32_t, std::uint32_t> desiredSize) override;
        void                     OnProcessInput(ImVec2 const & pos) override;
        void                     SetView(int index);
        void                     SaveCapture(std::filesystem::path const & path);
        void                     SetStyle(Style style) {
            _valid = false;
            _style = style;
        }
        void SetMsaa(int level) {
            _valid = false;
            _msaa  = level;
        }
        void SetStillTime(float seconds) {
            if (_time != seconds) _shadowDirty = true;
            _time    = seconds;
            _still   = true;
            _animate = false;
            _valid   = false;
        }

    private:
        struct PreparedScene {
            Engine::Scene    Land, Water;
            std::vector<int> DetailTypes;
        };
        static PreparedScene       PrepareScene(int index);
        void                       UploadScene(int index, PreparedScene && data);
        std::future<PreparedScene> _pending;
        int                        _requestedScene = 0;
        std::string                _loadError;

        Rendering::SceneObject       _land { 0 };
        Rendering::SceneObject       _water { 1 };
        Engine::GL::UniqueProgram    _surfaceProgram;
        Engine::GL::UniqueProgram    _skyProgram, _steamProgram;
        Engine::GL::UniqueProgram    _shadowProgram;
        Engine::GL::UniqueRenderItem _sky;
        Engine::GL::UniqueTexture2D  _noise;
        Engine::GL::UniqueProgram    _flowProgram;
        Engine::GL::UniqueProgram    _paintProgram;
        Engine::GL::UniqueProgram    _monetProgram, _toonProgram, _kuwaharaProgram;
        Engine::GL::UniqueProgram    _mangaProgram;
        using ColorFrame = Engine::GL::UniqueFrame<Engine::GL::UniqueTexture2D, void, Engine::Formats::RGBA8>;
        using GeometryFrame =
            Engine::GL::UniqueFrame<Engine::GL::UniqueTexture2D, Engine::Formats::D32, Engine::Formats::RGBA8, Engine::Formats::RGBA8>;
        GeometryFrame                 _geometry;
        Engine::GL::UniqueRenderFrame _mirror;
        ColorFrame                    _frame, _source, _flow, _wash, _styled, _history[2], _bright, _blur;
        Engine::GL::UniqueProgram     _aoProgram, _temporalProgram, _bloomProgram;
        glm::mat4                     _previousVP { 1 };
        glm::vec3                     _previousEye {};
        float                         _previousTime = 0;
        int                           _ping         = 0;
        bool                          _valid        = false;
        bool                          _reflection = true, _soft = false, _clouds = true, _temporal = true;
        float                         _ao = .38f, _bloom = .18f, _impasto = .75f;
        Style                         _style         = Style::VanGogh;
        float                         _dabSize       = 1.f;
        float                         _monetMix      = .95f;
        float                         _outline       = .65f;
        float                         _toonMix       = 1.f;
        float                         _mangaToneSize = 1.f;
        float                         _mangaInk      = .85f;
        float                         _mangaSpecular = .55f;
        float                         _hatching      = 1.f;
        float                         _brushSize     = 1.f;
        float                         _strength      = .95f;
        Engine::GL::UniqueDepthFrame  _shadow;
        glm::mat4                     _lightMatrix { 1 };
        float                         _time     = 0;
        float                         _speed    = 15;
        float                         _fog      = .0035f;
        float                         _exposure = 1.f;
        bool                          _animate = true, _still = false;
        bool                          _saveRequested   = false;
        char                          _exportPath[256] = "captures/landscape.png";
        std::string                   _exportMessage;
        int                           _sampleOptions = 1;
        bool                          _shadows       = true;
        bool                          _shadowDirty   = true;
        float                         _shadowTime    = 0;
        int                           _msaa          = 0;
        int                           _resolution    = 0;
        std::vector<int>              _detailTypes;
        int                           _scene = 0;
        glm::vec3                     _sun {};
        int                           _viewIndex = 0;
        std::size_t                   _triangles = 0;
        void                          RenderShadow();
        void                          ExportFrame();
        void                          ToggleAnimation();
    };
} // namespace VCX::Labs::NPRScene
