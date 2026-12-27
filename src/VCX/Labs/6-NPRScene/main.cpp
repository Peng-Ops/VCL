#include <iostream>
#include <string>
#include "Assets/bundled.h"
#include "Labs/6-NPRScene/App.h"

int main(int argc, char ** argv) {
    using namespace VCX;
    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);
        using namespace Labs::NPRScene;
        if (arg == "--genshin") arg = "--cartoon"; // Legacy capture commands.
        if (arg == "--monet") arg = "--oil";
        if (arg == "--original" || arg == "--vangogh" || arg == "--oil" || arg == "--cartoon" || arg == "--npr-pbr") {
            App::ExplicitStyle = true;
            App::InitialStyle = arg == "--original" ? Style::Original : arg == "--oil" ? Style::OilPainting
                              : arg == "--cartoon" ? Style::Cartoon : arg == "--npr-pbr" ? Style::MangaPBR : Style::VanGogh;
        }
        else if (arg == "--capture" && i + 1 < argc) Labs::NPRScene::App::CapturePath = argv[++i];
        else if (arg == "--gallery" && i + 1 < argc) Labs::NPRScene::App::GalleryPath = argv[++i];
        else if (arg == "--scene" && i + 1 < argc) {
            std::string scene(argv[++i]);
            if (scene.size()!=1 || scene[0]<'1' || scene[0]>'6') {
                std::cerr << "--scene must be 1 to 6\n";
                return 1;
            }
            Labs::NPRScene::App::InitialScene = scene[0] - '1';
        } else if (arg == "--view" && i + 1 < argc) {
            std::string view(argv[++i]);
            if (view.size() != 1 || view[0] < '1' || view[0] > '4') {
                std::cerr << "--view must be 1, 2, 3 or 4\n";
                return 1;
            }
            Labs::NPRScene::App::InitialView = view[0] - '1';
        } else {
            std::cout << "Usage: lab6 [--original|--vangogh|--oil|--cartoon|--npr-pbr] [--scene 1..6] [--view 1..4] [--capture path.png] [--gallery folder]\n";
            return arg == "--help" ? 0 : 1;
        }
    }
    return Engine::RunApp<Labs::NPRScene::App>(Engine::AppContextOptions {
        .Title = "Lab 6 | Landscape Gallery",
        .WindowSize = { 1600, 1000 },
        .FontSize = 17,
        .IconFileNames = Assets::DefaultIcons,
        .FontFileNames = Assets::DefaultFonts,
    });
}
