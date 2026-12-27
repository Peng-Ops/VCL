#pragma once
#include "Engine/Scene.h"

namespace VCX::Labs::NPRScene {
    struct View { char const * Name; glm::vec3 Eye, Target; };
    struct Location {
        char const * Name;
        glm::vec3 Sun;
        float Fog;
        View Views[4];
    };
    float TerrainHeight(int id, float x, float z);
    inline Location const Locations[] = {
        {"Golden Fields", {-.85f,.55f,.42f}, .004f, {
            {"Windmill trail",{12,6,32},{0,6,0}}, {"Wheat level",{-6,2,21},{1,7,0}},
            {"Farmstead",{3,5,-10},{-6,3,-20}}, {"Hilltop",{24,17,-28},{-3,5,0}}}},
        {"Sakura Shrine", {-.65f,.9f,.5f}, .008f, {
            {"Pilgrim path",{0,30,58},{0,10,-20}}, {"Crossing",{32,18,-4},{0,10,-20}},
            {"Sanctuary",{9,11,-4},{0,11,-19}}, {"Spring canopy",{-15,32,19},{0,7,-6}}}},
        {"White Cliffs", {-.55f,.85f,.7f}, .003f, {
            {"Headland",{30,21,35},{4,12,0}}, {"Beach",{39,5,12},{4,12,0}},
            {"Sailboats",{53,8,-34},{19,9,-5}}, {"Lantern deck",{4,27,3},{29,2,8}}}},
        {"Starry Village", {-.4f,.8f,-.6f}, .005f, {
            {"Moonrise",{16,15,42},{0,13,-8}}, {"Stone bridge",{0,3,24},{0,8,-10}},
            {"Chapel",{6,5,10},{0,10,-11}}, {"Valley",{-22,26,15},{0,5,-10}}}},
        {"Autumn Railway", {-.75f,.6f,.55f}, .005f, {
            {"Viaduct",{14,16,39},{0,11,0}}, {"Riverbed",{2,3,23},{0,9,0}},
            {"Trackside",{-24,19,7},{0,14,0}}, {"High pass",{-24,32,-36},{0,9,1}}}},
        {"Rivermeadow", {-.6f,1,.45f}, .0035f, {
            {"Meadow overlook",{65,34,76},{-9,3,-14}}, {"Riverside bridge",{30,7,35},{-13,4,-13}},
            {"Village lane",{-29,5,20},{-23,5,-30}}, {"River valley",{-1,12,-56},{10,2,35}}}}
    };
    std::vector<int> BuildLocation(int id, Engine::Scene & land, Engine::Scene & water);
}
