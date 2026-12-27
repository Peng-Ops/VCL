#include <charconv>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

#include "Assets/bundled.h"
#include "Labs/6-NPRScene/App.h"
#include "Labs/6-NPRScene/Locations.h"

namespace {
    using namespace VCX::Labs::NPRScene;
    constexpr char usage[] =
        "Usage: lab6 [--original|--vangogh|--oil|--cartoon|--npr-pbr] [--scene 1..6] [--view 1..4]\n"
        "            [--msaa 1|2|4|8] [--capture path.png | --gallery folder | --benchmark frames]\n"
        "            [--size WIDTHxHEIGHT] [--time seconds]\n"
        "  --time sets a fixed time for --capture or --gallery (default 0).\n"
        "  --size sets the initial window or exact batch size (default 1600x1000).\n"
        "  --gallery exports all scenes/views unless --scene or --view filters them.\n";

    template<class T> T number(std::string_view text, T min, T max) {
        T    n {};
        auto end     = text.data() + text.size();
        auto [p, ec] = std::from_chars(text.data(), end, n);
        if (ec != std::errc() || p != end || ! (n >= min && n <= max))
            throw std::invalid_argument("Invalid numeric argument: " + std::string(text));
        return n;
    }

    bool parse(int argc, std::filesystem::path::value_type ** argv, LaunchOptions & options) {
        bool styleSet = false, timeSet = false;
        for (int i = 1; i < argc; ++i) {
            auto arg = std::filesystem::path(argv[i]).string();
            // Keep paths in the native filesystem encoding, including on Windows.
            auto value = [&]() -> std::filesystem::path {
                if (++i >= argc || ! argv[i][0] || (argv[i][0] == '-' && argv[i][1] == '-'))
                    throw std::invalid_argument("Missing value for " + arg);
                return argv[i];
            };
            if (arg == "--help") return false;
            if (arg == "--capture") options.CapturePath = value();
            else if (arg == "--gallery") options.GalleryPath = value();
            else if (arg == "--benchmark") options.BenchmarkFrames = number(value().string(), 1, 100000);
            else if (arg == "--time") {
                options.Time = number(value().string(), 0.f, 86400.f);
                timeSet      = true;
            } else if (arg == "--size") {
                auto size = value().string();
                auto x    = size.find('x');
                if (x == size.npos) throw std::invalid_argument("Use --size WIDTHxHEIGHT");
                options.Size = { number(size.substr(0, x), 64u, 8192u), number(size.substr(x + 1), 64u, 8192u) };
            } else if (arg == "--msaa") {
                int samples = number(value().string(), 1, 8);
                if ((samples & (samples - 1)) != 0) throw std::invalid_argument("Use --msaa 1, 2, 4 or 8");
                options.Msaa = int(std::log2(samples));
            } else if (arg == "--scene") {
                options.Scene       = number(value().string(), 1, int(std::size(Locations))) - 1;
                options.SingleScene = true;
            } else if (arg == "--view") {
                options.View       = number(value().string(), 1, int(std::size(Locations[0].Views))) - 1;
                options.SingleView = true;
            } else {
                if (styleSet) throw std::invalid_argument("Choose only one rendering style");
                if (arg == "--original") options.Mode = Style::Original;
                else if (arg == "--vangogh") options.Mode = Style::VanGogh;
                else if (arg == "--oil" || arg == "--monet") options.Mode = Style::OilPainting;
                else if (arg == "--cartoon" || arg == "--genshin") options.Mode = Style::Cartoon;
                else if (arg == "--npr-pbr") options.Mode = Style::MangaPBR;
                else throw std::invalid_argument("Unknown option: " + arg);
                styleSet = true;
            }
        }
        int outputs = int(! options.CapturePath.empty()) + int(! options.GalleryPath.empty());
        if (outputs + int(options.BenchmarkFrames > 0) > 1)
            throw std::invalid_argument("Choose one of --capture, --gallery or --benchmark");
        if (timeSet && outputs == 0) throw std::invalid_argument("--time requires --capture or --gallery");
        if (! options.CapturePath.empty()) {
            if (! options.CapturePath.has_extension()) options.CapturePath.replace_extension(".png");
            auto ext = options.CapturePath.extension().string();
            if (ext != ".png" && ext != ".PNG") throw std::invalid_argument("--capture expects a PNG filename");
        }
        if (options.Batch() && ! styleSet) options.Mode = Style::Original;
        return true;
    }
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t ** argv) try {
#else
int main(int argc, char ** argv) try {
#endif
    using namespace VCX;
    namespace fs   = std::filesystem;
    auto & options = Labs::NPRScene::App::Options;
    if (! parse(argc, argv, options)) {
        std::cout << usage;
        return 0;
    }
    // Keep relative exports anchored to the caller even when launched from the source tree.
    for (auto path : { &options.CapturePath, &options.GalleryPath })
        if (! path->empty()) *path = fs::absolute(*path);
    auto bin    = fs::absolute(argv[0]).parent_path();
    auto shader = fs::path("assets/shaders/lab6/landscape.frag");
    if (fs::is_regular_file(bin / shader)) fs::current_path(bin);
    if (! fs::is_regular_file(shader))
        throw std::runtime_error("Lab 6 cannot find assets/shaders/lab6. Keep the assets folder beside the executable.");
    return Engine::RunApp<Labs::NPRScene::App>(Engine::AppContextOptions {
        .Title         = "Lab 6 | Landscape Gallery",
        .WindowSize    = options.Batch() ? std::pair { 1600u, 1000u } : options.Size,
        .FontSize      = 17,
        .IconFileNames = Assets::DefaultIcons,
        .FontFileNames = Assets::DefaultFonts,
        .Visible       = ! options.Batch(),
    });
} catch (std::exception const & e) {
    std::cerr << e.what() << '\n' << usage;
    return 1;
}
