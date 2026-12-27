#pragma once
#include "Engine/Scene.h"

namespace VCX::Labs::NPRScene {
    struct View {
        char const * Name;
        glm::vec3    Eye, Target;
        float        Fovy;
    };
    struct Location {
        char const * Name;
        glm::vec3    Sun;
        float        Fog;
        View         Views[4];
    };
    float TerrainHeight(int id, float x, float z);
    float NavigationFloor(int id, float x, float z, float eyeY);

    // clang-format off
    inline Location const Locations[] = {
        { "Golden Fields", { -.75f, .48f, .70f }, .0048f, {
            { "Windmill trail", { -9, 4.6f, 36 }, { -2.8f, 6.65f, -1 }, 44 },
            { "Wheat level", { 8, 2.6f, 24 }, { -1.8f, 7.f, 1 }, 53 },
            { "Farmstead", { -5, 4, -6 }, { -4.2f, 2.8f, -20 }, 49 },
            { "Hilltop", { 28, 20, 36 }, { -4, 3, -4 }, 40 }
        } },
        { "Sakura Shrine", { -.65f, .92f, .68f }, .0064f, {
            { "Pilgrim path", { .25f, 12, 40 }, { 0, 5.4f, -10 }, 39 },
            { "Crossing", { 16, 5.4f, 15 }, { 0, 3.8f, 7 }, 44 },
            { "Sanctuary", { 10.3f, 9.5f, -2.6f }, { 0, 10.7f, -19 }, 53 },
            { "Spring canopy", { -11, 21, 28 }, { 0, 6, -6 }, 48 }
        } },
        { "White Cliffs", { .65f, .68f, .52f }, .0044f, {
            { "Headland", { 38, 18, 46 }, { 6, 13, 0 }, 41 },
            { "Beach", { 45, 4, 15 }, { 4, 11, 0 }, 49 },
            { "Sailboats", { 57, 7, -33 }, { 16, 9, -4 }, 42 },
            { "Lantern deck", { 4, 24, 6 }, { 31, 5, -1 }, 52 }
        } },
        { "Starry Village", { -.44f, .84f, .48f }, .006f, {
            { "Moonrise", { 10, 8, 43 }, { 0, 10, -9 }, 46 },
            { "Stone bridge", { 2.5f, 4.3f, 27 }, { 0, 8.4f, -10 }, 43 },
            { "Chapel", { -5.3f, 5.4f, 11 }, { .5f, 10.6f, -12 }, 55 },
            { "Valley", { -26, 24, 25 }, { 0, 6, -7 }, 46 }
        } },
        { "Autumn Railway", { -.65f, .59f, .7f }, .0053f, {
            { "Viaduct", { 9, 16, 49 }, { -1, 10, 0 }, 36 },
            { "Riverbed", { 1, 2.8f, 37 }, { 0, 8.6f, 1 }, 44 },
            { "Trackside", { -29, 20, 8 }, { 0, 13, -1 }, 42 },
            { "High pass", { -24, 32, -43 }, { 1, 9, 1 }, 40 }
        } },
        { "Rivermeadow", { -.6f, .72f, .62f }, .0033f, {
            { "Meadow overlook", { 56, 27, 68 }, { -13, 4, -12 }, 38 },
            { "Riverside bridge", { 27, 5.6f, 31 }, { -7, 5, -3 }, 44 },
            { "Village lane", { -24, 5.1f, 19 }, { -27.5f, 6, -26 }, 46 },
            { "River valley", { -2, 8.3f, -44 }, { 11, 5, 10 }, 42 }
        } }
    };
    // clang-format on

    std::vector<int> BuildLocation(int id, Engine::Scene & land, Engine::Scene & water);
}
