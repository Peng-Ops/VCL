#include "Locations.h"
#include "Engine/loader.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <unordered_map>

namespace VCX::Labs::NPRScene {
    namespace {
        using V              = glm::vec3;
        constexpr float tau  = 6.2831853f;
        constexpr int   wood = 0x74402c, red = 0xb93224, tile = 0x334354, ivory = 0xffedc9, stone = 0x99928b, lamp = 0xffcc63,
                      pine = 0x245143, brass = 0xd79e42;

        // One batch for the flat kit models. A float represents every 24-bit RGB
        // value exactly. UV.x carries a tag (lamp, train, masonry or boat), UV.y
        // carries the pigment. Textured assets retain their original UVs.
        struct Brush {
            Engine::Scene &                   scene;
            std::unordered_map<int, unsigned> palette;
            std::vector<int>                  detailTypes;
            float                             motion = 0;
            explicit Brush(Engine::Scene & target): scene(target), detailTypes(target.Materials.size()) {}
            // Palette entries with the same RGB may need different vertex or fragment logic.
            Engine::SurfaceMesh & mesh(int rgb, int type = 0) {
                auto [it, added] = palette.try_emplace(rgb | (type << 24), unsigned(scene.Models.size()));
                if (added) {
                    scene.Models.emplace_back().MaterialIndex = unsigned(scene.Materials.size());
                    detailTypes.push_back(type);
                    auto & m = scene.Materials.emplace_back();
                    m.Blend  = Engine::BlendMode::Opaque;
                    m.Albedo.Fill(glm::vec4(float(rgb >> 16) / 255, float((rgb >> 8) & 255) / 255, float(rgb & 255) / 255, 1));
                }
                return scene.Models[it->second].Mesh;
            }
            void tri(V a, V b, V c, int color) {
                V n = glm::cross(b - a, c - a);
                if (glm::dot(n, n) < 1e-12f) return;
                n        = glm::normalize(n);
                auto & m = mesh(0xffffff, 12);
                for (V p : { a, b, c }) {
                    m.Indices.push_back(unsigned(m.Positions.size()));
                    m.Positions.push_back(p);
                    m.Normals.push_back(n);
                    m.TexCoords.emplace_back(color == lamp ? 1.f : motion, float(color));
                }
            }
            void quad(V a, V b, V c, V d, int col) {
                tri(a, b, c, col);
                tri(a, c, d, col);
            }
            void block(V p, V x, V y, V z, int col) {
                for (float k : { -1.f, 1.f }) {
                    V a = p + k * x, b = p + k * y, c = p + k * z;
                    quad(a - y - k * z, a + y - k * z, a + y + k * z, a - y + k * z, col);
                    quad(b - z - k * x, b + z - k * x, b + z + k * x, b - z + k * x, col);
                    quad(c - x - k * y, c + x - k * y, c + x + k * y, c - x + k * y, col);
                }
            }
            void box(V p, V size, int col) { block(p, { size.x / 2, 0, 0 }, { 0, size.y / 2, 0 }, { 0, 0, size.z / 2 }, col); }
            void beam(V a, V b, float r, int col) {
                V d = (b - a) * .5f;
                V x = glm::normalize(glm::cross(d, std::abs(d.y) < .99f * glm::length(d) ? V(0, 1, 0) : V(0, 0, 1)));
                block(a + d, x * r, d, glm::normalize(glm::cross(x, d)) * r, col);
            }
            void taper(V p, float r, float top, float h, int col, int sides = 12) {
                V q = p + V(0, h, 0);
                for (int i = 0; i < sides; ++i) {
                    float a = tau * i / sides, b = tau * (i + 1) / sides;
                    V     u(cosf(a), 0, sinf(a)), v(cosf(b), 0, sinf(b));
                    quad(p + r * u, q + top * u, q + top * v, p + r * v, col);
                    tri(q, q + top * v, q + top * u, col);
                    tri(p, p + r * u, p + r * v, col);
                }
            }
            void crown(V p, float r, float h, int col) {
                taper(p - V(0, h * .45f, 0), .21f * r, r, .45f * h, col, 7);
                taper(p, r, r * .52f, h * .42f, col, 7);
                taper(p + V(0, h * .42f, 0), r * .52f, 0, h * .1f, col, 7);
            }
        };

        struct World : Brush {
            int          id;
            std::mt19937 rng;
            World(Engine::Scene & scene, int i): Brush { scene }, id(i), rng(9421 + i) {}
            // Kenney uses flat pigments or palette UVs. Sample each face once and
            // merge repeated placements into the same draw batches as the terrain.
            std::unordered_map<std::string, Engine::Scene> assets;
            void                                           place(std::string const & name, V pos, V scale, float yaw = 0) {
                auto [it, first] = assets.try_emplace(name);
                if (first) {
                    it->second = Engine::LoadScene("assets/scenes/gallery/" + name + ".yaml");
                    if (it->second.Models.empty()) throw std::runtime_error("Cannot load gallery mesh: " + name);
                }
                float c = cosf(yaw), sn = sinf(yaw);
                auto  transform = [&](V v) {
                    v *= scale;
                    return pos + V(c * v.x + sn * v.z, v.y, c * v.z - sn * v.x);
                };
                for (auto const & model : it->second.Models) {
                    auto const & m   = model.Mesh;
                    auto const & tex = it->second.Materials.at(model.MaterialIndex).Albedo;
                    for (size_t i = 0; i < m.Indices.size(); i += 3) {
                        auto a = m.Indices[i], b = m.Indices[i + 1], e = m.Indices[i + 2];
                        auto uv = m.IsTexCoordAvailable() ? (m.TexCoords[a] + m.TexCoords[b] + m.TexCoords[e]) / 3.f : glm::vec2(0);
                        uv = glm::clamp(uv, glm::vec2(0), glm::vec2(.99999f));
                        auto rgb = tex.At(size_t(uv.x * tex.GetSizeX()), size_t(uv.y * tex.GetSizeY()));
                        int  col = (int(rgb.r * 255 + .5f) << 16) | (int(rgb.g * 255 + .5f) << 8) | int(rgb.b * 255 + .5f);
                        if (name == "torii") {
                            float y = (m.Positions[a].y + m.Positions[b].y + m.Positions[e].y) / 3.f;
                            col = y > 4.73f || y < .39f ? tile : 0xd43218;
                        }
                        if (name == "train-locomotive-a" && rgb.g > rgb.r * 1.15f) col = red;
                        if (name == "train-locomotive-passenger-a" && rgb.r > .65f && rgb.g > .65f && rgb.b > .65f) col = 0xc43822;
                        if (name == "roof-gable") col = id == 3 ? tile : red;
                        if (name == "rock_largeA" || name == "rock_largeB")
                            col = id == 4 ? (rgb.r > rgb.g ? 0x5e5350 : 0x998575) : (rgb.r > rgb.g ? 0x89898c : 0xb7b9b0);
                        if (name == "wall-window-shutters" && rgb.b > rgb.r) col = ivory;
                        tri(transform(m.Positions[a]), transform(m.Positions[b]), transform(m.Positions[e]), col);
                    }
                }
            }
            // Keep full UVs and smooth normals for textured meshes. Shared material
            // indices let repeated instances reuse their textures and one draw call.
            std::unordered_map<std::string, unsigned> batches;
            void                                      detail(std::string const & name, V center, V scale, float yaw = 0) {
                auto [it, first] = batches.try_emplace(name, unsigned(scene.Models.size()));
                if (first) {
                    std::string dir   = "assets/scenes/gallery/detail/" + name + "/";
                    auto &      asset = assets[name];
                    asset             = Engine::LoadScene(dir + "mesh.yaml");
                    if (asset.Models.size() != 1 || ! asset.Models[0].Mesh.IsTexCoordAvailable()
                        || ! asset.Models[0].Mesh.IsNormalAvailable())
                        throw std::runtime_error("Missing textured gallery mesh: " + name);
                    auto & mat = asset.Materials.at(asset.Models[0].MaterialIndex);
                    if (mat.Normal.GetSizeX() == 1) mat.Normal = Engine::LoadImageRGBA(dir + "normal.jpg");
                    if (mat.PBR.GetSizeX() == 1 && std::filesystem::exists(dir + "orm.jpg"))
                        mat.PBR = Engine::LoadImageRGBA(dir + "orm.jpg");
                    if (mat.Albedo.GetSizeX() < 2 || mat.Normal.GetSizeX() < 2) throw std::runtime_error("Missing textures: " + name);
                    mat.Blend                                 = Engine::BlendMode::Opaque;
                    scene.Models.emplace_back().MaterialIndex = unsigned(scene.Materials.size());
                    scene.Materials.push_back(std::move(mat));
                    // Textured material families shared with landscape.frag. Type 2 also drives rotation.
                    int type = 1;
                    if (name == "dutch-wooden-windmill") type = 2;
                    else if (name == "pine-tree" || name == "cypress-tree") type = 3;
                    else if (name == "cherry-blossom-tree") type = 4;
                    else if (name == "coastal-cliff-01" || name == "granite-cliff-rock" || name == "stone-arch-bridge") type = 5;
                    else if (name == "wooden-garden-bridge" || name == "medieval-house" || name == "shinto-shrine") type = 6;
                    detailTypes.push_back(type);
                }
                auto const & src    = assets.at(name).Models.front().Mesh;
                auto &       dst    = scene.Models[it->second].Mesh;
                unsigned     offset = unsigned(dst.Positions.size());
                if (! offset) {
                    dst.Positions.reserve(src.Positions.size());
                    dst.Normals.reserve(src.Normals.size());
                    dst.TexCoords.reserve(src.TexCoords.size());
                    dst.Indices.reserve(src.Indices.size());
                }
                float      c = cosf(yaw), sn = sinf(yaw);
                auto       rotate = [&](V v) { return V(c * v.x + sn * v.z, v.y, c * v.z - sn * v.x); };
                bool const cliff = name == "coastal-cliff-01";
                for (size_t i = 0; i < src.Positions.size(); ++i) {
                    V point  = center + rotate(src.Positions[i] * scale);
                    V normal = rotate(src.Normals[i] / scale);
                    if (cliff) {
                        float z = point.z;
                        // The scan tapers at its ends. Extend the sea-facing part
                        // past the procedural bank and sink the outer edge into it.
                        float taper = glm::smoothstep(28.f, 38.f, std::abs(z));
                        point.x += 7.18f - 3 * sinf(z * .21f) - .0084f * z * z - 6.4f * taper;
                        // Inverse transpose of the shoreline shear, including the taper.
                        float t = glm::clamp((std::abs(z) - 28.f) * .1f, 0.f, 1.f);
                        float slope = .63f * cosf(z * .21f) + .0168f * z + std::copysign(3.84f * t * (1 - t), z);
                        normal.z += slope * normal.x;
                    }
                    dst.Positions.push_back(point);
                    dst.Normals.push_back(glm::normalize(normal));
                    dst.TexCoords.push_back(src.TexCoords[i]);
                }
                if (id == 2 && (cliff || name == "granite-cliff-rock")) {
                    // Neither the camera nor the planar reflection sees submerged rock.
                    for (size_t i = 0; i < src.Indices.size(); i += 3) {
                        unsigned a = offset + src.Indices[i], b = offset + src.Indices[i + 1], c = offset + src.Indices[i + 2];
                        if (std::max({ dst.Positions[a].y, dst.Positions[b].y, dst.Positions[c].y }) >= 0)
                            dst.Indices.insert(dst.Indices.end(), { a, b, c });
                    }
                } else {
                    for (auto index : src.Indices) dst.Indices.push_back(offset + index);
                }
            }
            float randf(float a, float b) { return a + (b - a) * std::generate_canonical<float, 24>(rng); }
            float path(float z) { return -4 + 3 * sinf(z * .16f); }
            float height(float x, float z) const { return TerrainHeight(id, x, z); }
            V     ground(float x, float z) const { return { x, height(x, z), z }; }

            // Continuous rings of ridges hide the edge of the ground mesh. Different
            // radial wavelengths give the near foothills and the skyline distinct shapes.
            void mountains() {
                auto &             m      = mesh(0x61746a, 8);
                constexpr unsigned slices = 480, rings = 44;
                m.Positions.reserve(slices * (rings + 1));
                m.TexCoords.reserve(slices * (rings + 1));
                m.Indices.reserve(slices * rings * 6);
                for (unsigned j = 0; j <= rings; ++j) {
                    float r = (id == 5 ? 123.f : 72.f) + 5.f * j;
                    for (unsigned i = 0; i < slices; ++i) {
                        float a = tau * i / slices;
                        float x = cosf(a), z = sinf(a);
                        float s         = a + .67f * id;
                        float foothills = 12 + 5 * sinf(8 * s) + 2.5f * sinf(19 * s);
                        float peaks     = 48 + 16 * sinf(5 * s) + 11 * cosf(12 * s) + 7 * sinf(21 * s);
                        float ridge     = r + 10 * cosf(9 * s) + 8 * sinf(4 * s);
                        float noise = 4 * sinf(22 * s + r * .068f) + 2.5f * sinf(43 * s - r * .11f) + 1.7f * cosf(73 * s + r * .127f)
                            + .9f * sinf(157 * s - r * .37f);
                        float y = 4 + foothills * std::max(0.f, 1 - std::abs(r - 125) / 48)
                            + peaks * std::max(0.f, 1 - std::abs(ridge - 213) / 76) + noise;
                        if (id == 0) y *= .7f;
                        if (id == 1) y = y * .58f + 12;
                        if (id == 2) y = y * .6f * (1 - glm::smoothstep(-.87f, -.61f, x)) - 6.f;
                        if (id == 3) y *= .58f;
                        y = glm::mix(-10.f, y, id == 5 ? glm::smoothstep(128.f, 165.f, r) : glm::smoothstep(78.f, 106.f, r));
                        if (id == 2 && x > -.55f) y = -9;
                        m.Positions.emplace_back(r * x, y, r * z);
                        m.TexCoords.emplace_back(0.f);
                        if (j == 0) continue;
                        unsigned p = (j - 1) * slices + i, q = (j - 1) * slices + (i + 1) % slices;
                        m.Indices.insert(m.Indices.end(), { p, q, p + slices, q, q + slices, p + slices });
                    }
                }
                m.Normals = m.ComputeNormals();
            }
            void terrain() {
                int           col = id == 0 ? 0xd6a039 : id == 4 ? 0xa46732 : id == 3 ? 0x477054 : 0x82b94f;
                auto &        m   = mesh(col, 7);
                constexpr int n   = 181;
                m.Positions.reserve(n * n);
                m.Normals.reserve(n * n);
                m.TexCoords.reserve(n * n);
                m.Indices.reserve(6 * (n - 1) * (n - 1));
                for (int i = 0; i < n; i++)
                    for (int j = 0; j < n; j++) {
                        float x = float(i - n / 2), z = float(j - n / 2);
                        m.Positions.push_back(ground(x, z));
                        // Compute once per shared vertex, not four height queries per pixel.
                        V normal(height(x - .45f, z) - height(x + .45f, z), .9f, height(x, z - .45f) - height(x, z + .45f));
                        m.Normals.push_back(glm::normalize(normal));
                        m.TexCoords.emplace_back(x, z);
                        if (i < n - 1 && j < n - 1) {
                            unsigned a = i * n + j;
                            m.Indices.insert(m.Indices.end(), { a, a + 1, a + n + 1, a, a + n + 1, a + n });
                        }
                    }
                mountains();
            }
            // Clustered canopies use shared rings, with a darker underside and
            // broad outward normals. The slight asymmetry breaks up repeated crowns.
            void cluster(V p, V axes, int col, float phase, float taper = 0.f) {
                auto &             m     = mesh(col, 9);
                unsigned           first = unsigned(m.Positions.size());
                constexpr unsigned sides = 7;
                auto               point = [&](V unit, float scale) {
                    m.Positions.push_back(p + unit * axes * scale);
                    m.Normals.push_back(glm::normalize(unit / axes));
                    m.TexCoords.emplace_back(0, unit.y * .5f + .5f);
                };
                point({ 0, -1, 0 }, 1);
                for (unsigned ring = 0; ring < 2; ring++) {
                    float y = ring ? .38f : -.46f;
                    for (unsigned k = 0; k < sides; k++) {
                        float a = tau * (k + .4f * ring) / sides + phase;
                        float r = (.93f - y * taper) * (1 + .12f * sinf(a * 3 + phase * 4));
                        point({ r * cosf(a), y + .14f * sinf(a * 2 + phase), r * sinf(a) }, 1);
                    }
                }
                point({ 0, 1, 0 }, .94f);
                for (unsigned k = 0; k < sides; k++) {
                    unsigned a = first + 1 + k, b = first + 1 + (k + 1) % sides;
                    m.Indices.insert(
                        m.Indices.end(),
                        { first, a, b, a, a + sides, b, b, a + sides, b + sides, first + 2 * sides + 1, b + sides, a + sides });
                }
            }
            void tree(V p, float h, int col, bool tall = false) {
                float angle = randf(0, tau);
                if (tall && id == 0 && glm::length(p) < 27) {
                    detail("cypress-tree", p + V(0, .45f * h, 0), V(h / 1.92f), angle);
                    return;
                }
                float r = h * (tall ? .021f : .031f);
                taper(p - V(0, .28f, 0), r * 1.34f, r * .6f, h * .64f, 0x553a34, 6);
                if (tall) {
                    for (int i = 0; i < 4; i++) {
                        float w = h * (.176f - .028f * i);
                        cluster(p + V(0, h * (.35f + .157f * i), 0), { w, .204f * h, w }, col, angle + 2.5f * i, 1.03f);
                    }
                    return;
                }
                float span = h * randf(.24f, .37f);
                for (int i = 0; i < 5; i++) {
                    float a      = angle + i * 2.4f;
                    float d      = i == 4 ? 0.f : span * randf(.48f, .79f);
                    V     center = p + V(cosf(a) * d, h * (.52f + .083f * i), sinf(a) * d);
                    if (i < 4) beam(p + V(0, h * (.29f + .06f * i), 0), center, r * .53f, 0x553a34);
                    float w = span * randf(.61f, .88f);
                    cluster(center, { w, w * randf(.75f, 1.04f), w * .94f }, col, a);
                    if (id == 1 || (id == 4 && i % 2 == 0)) {
                        int accent = id == 1 ? (i % 2 ? 0xffd9de : 0xef91ad) : (i % 2 ? 0xf3b13c : 0xde5625);
                        cluster(center + V(sinf(a) * w * .72f, .37f * w, cosf(a) * w * .72f), V(w * .55f), accent, a + 1);
                    }
                }
            }
            // A ribbon has a root, a flexible tip and optionally a grain head.
            // UV.x stores the wind weight and UV.y the tint along the stem.
            void blade(V root, V tip, V width, int col, bool grain) {
                auto & m      = mesh(col, 10);
                auto   vertex = [&](V p, float weight, float tint) {
                    m.Positions.push_back(p);
                    m.Normals.emplace_back(.08f, .97f, .22f);
                    m.TexCoords.emplace_back(weight, tint);
                };
                unsigned a = unsigned(m.Positions.size());
                vertex(root - width, 0, 0);
                vertex(root + width, 0, 0);
                vertex(tip, 1, .8f);
                m.Indices.insert(m.Indices.end(), { a, a + 2, a + 1 });
                if (grain) {
                    V d = (tip - root) * .2f;
                    vertex(tip - width * 1.6f, 1, 1);
                    vertex(tip + width * 1.6f, 1, 1);
                    vertex(tip + d * 1.32f, 1.24f, 1);
                    vertex(tip - d * .55f, .89f, .74f);
                    m.Indices.insert(m.Indices.end(), { a + 3, a + 5, a + 4, a + 3, a + 4, a + 6 });
                }
            }
            void flowers(V root, float h, int col) {
                V center = root + V(.06f, h, 0);
                V w(.017f, 0, 0);
                tri(root - w, center, root + w, 0x5f7331);
                float r = std::clamp(h * .23f, .055f, .165f);
                for (int i = 0; i < 5; ++i) {
                    float a = tau * i / 5.f + h;
                    V     v(cosf(a), .36f + .2f * sinf(3 * a), sinf(a));
                    V     side(-sinf(a), 0, cosf(a));
                    quad(center, center + r * (v * .62f + side * .46f), center + r * v, center + r * (v * .62f - side * .46f), col);
                }
                tri(center + V(-.3f, .12f, -.23f) * r, center + V(.04f, .18f, .36f) * r, center + V(.3f, .11f, -.24f) * r, 0x9e5027);
            }
            void meadow(float left, float right, float nearZ, float farZ, int count) {
                constexpr int colors[]  = { 0x83943a, 0x647933, 0x96aa40, 0x72893d };
                constexpr int blossom[] = { 0xffce53, 0xfaebcb, 0xaba2ed, 0xf891a2 };
                for (int i = 0; i < count; i++) {
                    float x = randf(left, right), z = randf(nearZ, farZ);
                    V     p = ground(x, z);
                    float d = std::abs(x - 9 - 9 * sinf(z * .020f) - 3 * sinf(z * .058f));
                    if (p.y < .24f
                        || (id == 2
                            && (p.y < 11 || x * x + z * z < 8 || (x < -3 && x > -11 && z > 1 && z < 7)
                                || (x >= -7 && x < 0 && std::abs(z - 1.4f + .66f * x) < 1.08f)))
                        || (id == 1 && (std::abs(x) < 3.f || z < -13.f)) || (id == 4 && (std::abs(z) < 3 || p.y < 1.4f))
                        || (id == 3 && (std::abs(x) < 2.6f || std::abs(z) < 2.f))
                        || (id == 5
                            && (std::abs(x + 25) < 2.6f || std::abs(z - 8) < 2.5f || std::abs(z + 16) < 2.3f
                                || (d > 8.f && x > -19 && x < -8.f))))
                        continue;
                    float patch = .52f + .24f * sinf(x * .8f + .35f * z) + .24f * cosf(z * .62f);
                    if (randf(0, 1) > patch + .17f) continue;
                    float height = randf(.16f, .44f) * (.75f + patch);
                    int   col    = id == 4 ? (i % 2 ? 0xbb7025 : 0xe99533) : colors[i % 4];
                    for (int j = -1; j <= 1; j++) {
                        float a = randf(0, tau);
                        V     width(.042f * cosf(a), 0, .042f * sinf(a));
                        blade(p - V(0, .085f, 0), p + V(.17f * j, height * (1 - .24f * std::abs(j)), width.x * 4), width, col, false);
                    }
                    if (i % 9 == 0 && id != 4) flowers(p, height + .07f, id == 1 ? 0xffc5cf : blossom[i % 4]);
                }
            }
            void fallingLeaves() {
                // Each leaf has a shared phase for all four corners. The vertex shader
                // wraps it from the forest floor back to the canopy.
                int count = id == 1 ? 620 : 410;
                for (int i = 0; i < count; i++) {
                    float x = randf(-15, 15), z = randf(-19, 28);
                    V     p        = ground(x, z);
                    p.y            = std::max(p.y, .12f);
                    float    phase = randf(0, 1), size = randf(.038f, .098f);
                    int      color = id == 1 ? (i % 2 ? 0xffbed2 : 0xffeff1) : (i % 2 ? 0xffb434 : 0xb82c17);
                    auto &   m     = mesh(color, 11);
                    unsigned a     = unsigned(m.Positions.size());
                    for (glm::vec2 corner : { glm::vec2(-1, 0), { 0, 1 }, { 1, 0 }, { 0, -1 } }) {
                        m.Positions.push_back(p);
                        m.Normals.emplace_back(corner.x * size, corner.y * size * .65f, 0.f);
                        m.TexCoords.emplace_back(phase, id == 1 ? 9.f : 16.f);
                    }
                    m.Indices.insert(m.Indices.end(), { a, a + 1, a + 2, a, a + 2, a + 3 });
                }
            }
            void rivermeadow() {
                // The village OBJ stores a different material for every grass shade.
                // Mark the terrain by its material name, independent of OBJ ordering.
                for (auto & model : scene.Models) {
                    auto const & name = scene.Materials.at(model.MaterialIndex).Name;
                    if (! name.starts_with("meadow_") && name != "riverbank_sand" && name != "warm_earth") continue;
                    detailTypes[model.MaterialIndex] = 7;
                    auto & m                         = model.Mesh;
                    m.Normals.clear();
                    for (auto p : m.Positions) {
                        V n(height(p.x - 1, p.z) - height(p.x + 1, p.z), 2, height(p.x, p.z - 1) - height(p.x, p.z + 1));
                        m.Normals.push_back(glm::normalize(n));
                    }
                }
                mountains();
                meadow(-44, 42, -51, 49, 28600);
                // Small market on the west side of the lane, with striped canvas,
                // open crates, and wood framing. Keep building entrances clear.
                for (int index = 0; index < 2; ++index) {
                    float x = -31.5f, z = index == 0 ? 2.f : -10.f;
                    auto  P      = [&](float dx, float y, float dz) { return V(x + dx, 2.65f + y, z + dz); };
                    int   stripe = index == 0 ? 0xbf4a38 : 0x397479;
                    for (float k : { -1.f, 1.f }) {
                        box(P(k * .9f, 1.35f, 2 * k), { .15f, 2.7f, .15f }, wood);
                        box(P(k * .9f, 1.35f, -2 * k), { .15f, 2.7f, .15f }, wood);
                    }
                    for (int i = 0; i < 10; i++) {
                        float s   = -2.3f + i * .46f;
                        int   col = i % 2 ? stripe : ivory;
                        for (float k : { -1.f, 1.f }) {
                            float a = s + (1 - k) * .23f, b = a + .46f * k;
                            quad(P(0, 3.14f, a), P(0, 3.14f, b), P(k * 1.28f, 2.55f, b), P(k * 1.28f, 2.55f, a), col);
                            box(P(k * 1.28f, 2.41f, s + .23f), { .05f, .29f, .46f }, col);
                        }
                    }
                    box(P(.18f, .46f, 0), { 1.54f, .92f, 3.84f }, 0x79543b);
                    box(P(.18f, .98f, 0), { 1.71f, .16f, 4.1f }, 0xc4935b);
                    for (int n = 0; n < 5; n++) {
                        V p = P(.4f, 1.13f, (n - 2) * .76f);
                        box(p, { .84f, .22f, .71f }, wood);
                        for (float a : { -.19f, .19f })
                            for (float b : { -.16f, .16f }) crown(p + V(a, .18f, b), .16f, .28f, n % 2 ? 0xd95432 : 0xe4b237);
                    }
                }
                for (V pos : { ground(-29, -22), ground(-19, -10), ground(-31, 14), ground(-18, 16), ground(-7, 14), ground(1, 1),
                               ground(25, 15), ground(23, -8) }) {
                    tree(pos, randf(5, 8), 0x558547);
                }
                for (int i = 0; i < 2; i++) {
                    float z = i == 0 ? 12.f : -11.f;
                    for (int j = 0; j < 7; j++) {
                        float x = -7.f - 2.f * j;
                        V     a = ground(x, z), b = ground(x - 2, z);
                        box(a + V(0, .53f, 0), { .16f, 1.2f, .16f }, wood);
                        if (j < 6)
                            for (float h : { .48f, .9f }) beam(a + V(0, h, 0), b + V(0, h, 0), .056f, 0x95643f);
                    }
                }
            }
            void garden() {
                int colors[] = { 0xffb1c2, 0xf584a8, 0xffd4d2, 0xd64524, 0xee8625, 0xf8be37 };
                for (int i = 0; i < 470; i++) {
                    float x = randf(-56, 56), z = randf(-55, 55);
                    V     p = ground(x, z);
                    if (p.y < .4f || (id == 2 && (p.y < 11 || z > -12))
                        || (id == 4
                            && (std::abs(z) < 6 || std::abs(x) < 8 || (z > 0 && x > 0 && x < 28) || (z < 0 && x < 0 && x > -34)
                                || (z > 0 && z < 20 && x < 0 && x > -34)))
                        || (id == 0 && std::abs(x) < 32 && z > -21) || (id == 3 && std::abs(x) < 30 && z > -28)
                        || (id == 1 && std::abs(x) < 14 && z > -29) || (id == 1 && x > 0 && x < 30 && z > -17 && z < 22)
                        || (id == 3 && std::abs(x) < 24 && z > 2 && z < 47))
                        continue;
                    // Leave the near riverbank open in the two low viaduct views.
                    if (id == 4 && z >= 20 && x < 0 && x > -18) p = ground(x - 18, z);
                    if (id == 4 && std::abs(x) < 27 && std::abs(z) < 18 && i % 7 == 0) {
                        float h = randf(7, 12);
                        detail("pine-tree", p + V(0, .45f * h, 0), V(h / 1.9f), randf(0, tau));
                        continue;
                    }
                    int col = id == 1 ? colors[i % 3] : id == 4 ? colors[3 + i % 3] : i % 2 ? pine : 0x537932;
                    tree(p, randf(4.f, 9.6f), col, id == 0 || id == 3 || (id == 4 && i % 7 == 0));
                }
                if (id != 0) meadow(-38, 38, -33, 40, 17500);
            }
            void cottage(V p, float w, int roof) {
                float u = w * .5f;
                box(p + V(0, -.24f, 0), { w + .14f, .68f, w + .14f }, stone);
                int floors = id == 3 && roof == red ? 2 : 1;
                for (int level = 0; level < floors; level++)
                    for (int side = 0; side < 4; side++) {
                        float a = side * tau / 4;
                        for (int j = 0; j < 2; j++) {
                            float offset = (j - .5f) * u;
                            V     q    = p + V(.5f * u * cosf(a) + offset * sinf(a), level * u, -.5f * u * sinf(a) + offset * cosf(a));
                            bool  door = level == 0 && j == 0 && side == 3;
                            place(door ? "wall-door" : "wall-window-shutters", q, V(u), a);
                            if (! door) {
                                V facing(cosf(a), 0, -sinf(a)), right(sinf(a), 0, cosf(a));
                                V center = q + u * (.406f * facing + V(0, .5f, 0));
                                block(center, .016f * u * facing, { 0, .18f * u, 0 }, .2f * u * right, id == 3 ? lamp : tile);
                                block(center + .025f * u * facing, .012f * u * facing, { 0, .18f * u, 0 }, .012f * u * right, wood);
                            }
                        }
                    }
                V top = p + V(0, floors * u, 0);
                for (float k : { -1.f, 1.f })
                    place("roof-gable", top + V(k * w * .25f, 0, 0), { u, w * .8f, w + .22f }, k < 0 ? 0 : tau * .5f);
                place("chimney", top + V(0, w * .18f, 0), V(w * .46f));
            }
            void field() {
                for (int i = 0; i < 49500; i++) {
                    float x = randf(-38, 38), z = randf(-24, 42);
                    float gap = std::abs(x - path(z));
                    if (gap < 1.46f + randf(-.16f, .15f) || x * x + z * z < 13 || (z < -15 && z > -22)) continue;
                    float wave = sinf(.62f * x + .74f * z + 1.2f * cosf(.64f * z));
                    float a    = randf(0, tau);
                    float h    = randf(.77f, 1.11f) + wave * .12f;
                    V     p = ground(x, z), q = p + V(.2f + .1f * wave, h, .10f * sinf(a));
                    V     width(.049f * cosf(a), 0, .049f * sinf(a));
                    int   col = (wave + randf(-1.f, 1.f)) > .5f ? 0xeab348 : i % 3 ? 0xdb9130 : 0xffc454;
                    blade(p - V(0, .04f, 0), q, width, col, true);
                    if (i % 4 == 0) blade(p, p + V(-.15f, h * .83f, .24f), { .053f, 0, .05f }, 0xb97e2b, false);
                    if (i % 72 == 0 && z > 0) flowers(p, h + .25f, i % 144 == 0 ? 0xd53226 : 0xf05126);
                }
                for (int i = 0; i < 6; i++) tree(ground(-10 - i * 2.7f, -1 - i * 2.4f), randf(6, 11), pine, true);
                for (int i = 0; i < 12; i++) {
                    float z = 4 + 2.5f * i;
                    place("fence", ground(path(z) + 1.15f, z), { 2.5f, 3.6f, 2.62f }, atanf(.48f * cosf(z * .16f)));
                }
                place("cart", ground(-4, 4), V(2.7f), .5f);
                for (int i = 0; i < 6; i++)
                    detail("medieval-house", ground(-26 + i * 9.f, -19 - i % 2 * 4.f) + V(0, 3.1f, 0), V(3.55f), .18f * (i - 3));
                detail("dutch-wooden-windmill", { 0, 7.52f, 0 }, V(8));
            }
            void shrine() {
                for (int i = 0; i < 20; i++) box({ 0, 1.05f + i * .2f, 4 - i * .86f }, { 5, .42f, 1 }, stone);
                detail("wooden-garden-bridge", { 0, 2.05f, 10 }, { 6.55f, 3.3f, 4.2f }, tau / 4);
                for (float k : { -1.f, 1.f }) {
                    for (int i = 0; i < 7; i++) {
                        float z = 19 - i * 6.f;
                        if (i == 1 || i == 2 || (k > 0 && i >= 4)) continue;
                        float h = randf(8, 10);
                        detail("cherry-blossom-tree", ground(7.f * k, z) + V(0, .46f * h, 0), V(h / 1.89f), k * i);
                    }
                }
                for (float z : { 17.f, 3.f, -3.f }) {
                    V p = ground(0, z);
                    for (float k : { -1.f, 1.f }) {
                        V l = ground(3.6f * k, z);
                        taper(l, .32f, .19f, 1.4f, stone, 6);
                        box(l + V(0, 1.62f, 0), { .58f, .55f, .58f }, lamp);
                        taper(l + V(0, 1.9f, 0), .71f, 0, .52f, tile, 6);
                    }
                    place("torii", p, { 1.48f, 1.26f, 1.35f });
                }
                for (int i = 0; i < 420; i++) {
                    float x = randf(-7, 7), z = randf(-14, 26);
                    V     p = ground(x, z);
                    if (std::abs(x) < 2.6f || p.y < 0) continue;
                    crown(p + V(0, .08f, 0), randf(.04f, .13f), .057f, i % 2 ? 0xf584a8 : 0xffd4d2);
                }
                detail("shinto-shrine", { 0, 11.86f, -20 }, V(8.7f));
            }
            void coast() {
                detail("red-lighthouse", { 0, 20.25f, 0 }, V(9.3f));
                detail("medieval-house", ground(-7, 4) + V(0, 2.9f, 0), V(3.4f));
                // Wrap the local Poly Haven scan along the shoreline. Its long axis
                // is X in model space and its sea-facing normal points along +Z.
                detail("coastal-cliff-01", { 0, -1.67f, 0 }, { .84f, 1.47f, .89f }, tau / 4);
                for (float k : { -1.f, 1.f })
                    for (int i = 0; i < 2; i++) {
                        float z = k * (29 + 6.f * i);
                        float x = 7.f - 3 * sinf(z * .21f) - .012f * z * z;
                        detail("granite-cliff-rock", { x, 3, z }, { 6.4f, 7.8f, 8.3f }, k * (.35f + i));
                    }
                for (int i = 0; i < 42; i++) {
                    float z = randf(-34, 33);
                    float x = 11.f - 3 * sinf(z * .21f) - .012f * z * z + randf(0, 4);
                    float r = randf(.4f, 2.5f);
                    if (i % 21 == 0) detail("granite-cliff-rock", { x, .05f, z }, { r * 1.6f, r * .73f, r }, i * 1.73f);
                    else place(i % 2 ? "rock_largeA" : "rock_largeB", { x, -.27f, z }, V(r * 1.7f), i * 1.73f);
                }
                // A worn footpath links the lighthouse to the keeper's house.
                // A post-and-rail fence follows the edge of the promontory.
                V previous;
                for (int i = 0; i < 13; i++) {
                    float z = -11 + i * 2.1f;
                    float x = 3.8f - 3 * sinf(z * .21f) - .012f * z * z;
                    if (x * x + z * z < 10) x = std::sqrt(10 - z * z);
                    V post = ground(x, z);
                    box(post + V(0, .49f, 0), { .16f, 1.25f, .16f }, 0xb9966b);
                    if (i > 0)
                        for (float h : { .45f, .93f }) beam(previous + V(0, h, 0), post + V(0, h, 0), .05f, 0xa17c59);
                    previous = post;
                }
                motion = 5;
                place("ship-medium", { 23, -.49f, 2 }, V(.84f), 1.15f);
                motion = 6;
                place("ship-small", { 38, -.47f, -37 }, V(.76f), -.76f);
                motion = 7;
                place("ship-medium", { 53, -.61f, 13 }, V(1.01f), 1.4f);
                motion = 0;
            }
            void village() {
                for (int i = -5; i <= 5; i++)
                    for (int j = 0; j < 5; j++) {
                        if (std::abs(i) <= 1 && j < 4) continue;
                        float x = i * 6.f + randf(-.9f, .9f);
                        V     p = ground(x, 2.4f - 8.f * j + randf(-.85f, .85f));
                        if (j == 1 && std::abs(i) <= 3) detail("medieval-house", p + V(0, 2.95f, 0), V(3.35f), .06f * i);
                        else cottage(p, randf(3.4f, 5.1f), (i + j) % 3 ? tile : red);
                    }
                detail("white-wooden-chapel", { 0, 10.2f, -13 }, V(10.35f));
                // Recessed warm glass behind the chapel's open window tracery.
                for (float k : { -1.f, 1.f }) {
                    box({ k * 3.76f, 4.6f, -9.34f }, { 2.55f, 4.6f, .08f }, lamp);
                    box({ k * 3.76f, 4.6f, -9.27f }, { .085f, 4.6f, .08f }, wood);
                    box({ k * 3.76f, 4.6f, -9.27f }, { 2.55f, .085f, .08f }, wood);
                }
                detail("stone-arch-bridge", { 0, 1.04f, 11 }, { 8.4f, 7, 7.9f }, tau / 4);
                for (float k : { -1.f, 1.f }) {
                    for (int i = 0; i < 5; i++) tree(ground(k * 8, 3 - i * 6.f), randf(4, 8), pine, true);
                    for (float z : { 4.f, 18.f }) {
                        V base(2.9f * k, 1, z);
                        taper(base - V(0, .4f, 0), .21f, .15f, .92f, stone, 8);
                        taper(base, .115f, .082f, 2.4f, wood, 8);
                        taper(base + V(0, 2.19f, 0), .16f, .4f, .15f, tile, 6);
                        taper(base + V(0, 2.34f, 0), .28f, .31f, .58f, lamp, 6);
                        for (int n = 0; n < 6; n++) {
                            float a = n * tau / 6;
                            box(base + V(.3f * cosf(a), 2.62f, .3f * sinf(a)), { .047f, .65f, .047f }, tile);
                        }
                        taper(base + V(0, 2.92f, 0), .47f, .09f, .31f, tile, 6);
                        taper(base + V(0, 3.22f, 0), .07f, .035f, .18f, brass, 6);
                    }
                }
                for (int i = 0; i < 5; i++) tree(ground(-17 - i * 2.f, 20 + i * 1.f), randf(9, 17), pine, true);
            }
            // The railway deck is level at y=12.65. Build the arch soffits and
            // spandrels to that datum instead of cutting a pedestrian bridge mesh.
            void viaduct() {
                constexpr float half = 2.76f, spring = 3.5f, radius = 6.85f, deck = 12.34f;
                constexpr int   masonry = 0x998674, rim = 0xd5bb94, iron = 0x46403d;
                constexpr int   segments = 24;
                motion                   = 4; // Masonry material tag
                for (int span = -2; span <= 2; span++) {
                    float x   = span * 16.f;
                    auto  arc = [&](int i, float r, float z) {
                        float a = .5f * tau * i / segments;
                        return V(x + r * cosf(a), spring + r * sinf(a), z);
                    };
                    for (int i = 0; i < segments; i++) {
                        quad(
                            arc(i, radius, -half), arc(i, radius, half), arc(i + 1, radius, half), arc(i + 1, radius, -half), masonry);
                        for (float k : { -1.f, 1.f }) {
                            int a = k < 0 ? i + 1 : i, b = k < 0 ? i : i + 1;
                            V   p = arc(a, radius, k * half), q = arc(b, radius, k * half);
                            quad(p, V(p.x, deck, p.z), V(q.x, deck, q.z), q, masonry);
                            float z = k * (half + .035f);
                            quad(
                                arc(a, radius, z), arc(a, radius + .48f, z), arc(b, radius + .48f, z), arc(b, radius, z),
                                i % 2 ? rim : 0xb49c80);
                        }
                    }
                }
                for (int i = 0; i < 6; i++) {
                    float x = -40 + 16.f * i;
                    box({ x, 5.12f, 0 }, { 16 - 2 * radius, 14.44f, 2 * half }, masonry);
                    box({ x, .15f, 0 }, { 3.18f, 3.15f, 6.47f }, 0x72665d);
                    box({ x, 1.85f, 0 }, { 3.28f, .31f, 6.61f }, rim);
                    box({ x, spring, 0 }, { 2.8f, .36f, 6.06f }, rim);
                }
                motion = 0;
                box({ 0, 12.43f, 0 }, { 114, .44f, 5.95f }, 0x766656);
                for (float k : { -1.f, 1.f }) {
                    box({ 0, 12.16f, k * half }, { 82, .3f, .58f }, rim);
                    box({ 0, 12.75f, k * half }, { 82, .22f, .46f }, masonry);
                    for (int j = -16; j <= 16; j++) box({ j * 2.5f, 13.17f, k * half }, { .13f, .92f, .13f }, iron);
                    for (float y : { 13.06f, 13.59f }) box({ 0, y, k * half }, { 80.22f, .09f, .11f }, iron);
                }
            }
            void railway() {
                // Group exposed stones and low bushes on the bends. Keep the channel
                // under the arches clear and let the water hide the rock bases.
                for (int side : { -1, 1 })
                    for (int group = 0; group < 19; ++group) {
                        float z = randf(-46, 36);
                        if (std::abs(z) < 5) continue;
                        float bend = -3 * sinf(z * .13f);
                        for (int i = 0; i < 5; ++i) {
                            float x = bend + side * randf(6.5f, 9.4f);
                            float w = z + randf(-2, 2);
                            float r = randf(.64f, 2.65f);
                            V     boulder(x, std::max(-.33f, height(x, w) - .46f), w);
                            place(i % 2 ? "rock_largeA" : "rock_largeB", boulder, { r, 1.24f * r, r }, i * 1.75f);
                        }
                        for (int i = 0; i < 9; ++i) {
                            float x       = bend + side * randf(9.5f, 14.5f);
                            float w       = z + randf(-2.5f, 2.5f);
                            V     p       = ground(x, w);
                            float r       = randf(.5f, 1.28f);
                            int   pigment = i % 3 == 0 ? 0xde8826 : i % 3 == 1 ? 0xaa4a22 : 0x9e3b18;
                            if (p.y > .55f) cluster(p + V(0, .12f, 0), { r, .91f * r, .88f * r }, pigment, w);
                        }
                    }
                viaduct();
                constexpr float unit = 2.65f;
                for (int i = -21; i <= 21; i++) place("track-detailed", { i * unit, 12.65f, 0 }, V(unit), tau / 4);
                motion = 2;
                place("train-locomotive-a", { 5.2f * unit, 13.04f, 0 }, V(unit), tau / 4);
                for (int i = -2; i < 2; i++)
                    place("train-locomotive-passenger-a", { (i * 2.6f - .15f) * unit, 13.04f, 0 }, V(unit), tau / 4);
                motion = 0;
            }
        };
    } // namespace

    float TerrainHeight(int id, float x, float z) {
        if (id == 5) {
            // Match the village terrace and the two banks in tools/build_rivermeadow.py.
            float wave    = sinf(x * .016f + z * .009f);
            float base    = 2.2f + 1.1f * sinf(x * .035f) * cosf(z * .034f) + 2.4f * wave * wave;
            float village = (1 - glm::smoothstep(19.f, 32.f, std::abs(x + 27))) * (1 - glm::smoothstep(28.f, 44.f, std::abs(z + 15)));
            float offset  = std::abs(x - 9 - 9 * sinf(z * .020f) - 3 * sinf(z * .058f));
            float width   = 5 + .7f * sinf(z * .027f);
            return glm::mix(-1.25f, glm::mix(base, 2.65f, village), glm::smoothstep(width - .6f, width + 5.f, offset));
        }
        float hill = std::sin(.12f * x + .06f * z) + .6f * std::cos(.17f * z);
        float edge = std::max(0.f, std::sqrt(x * x + z * z) - 46);
        float rim  = std::min(edge, 20.f) * (.14f + .042f * std::sin(.16f * x) + .05f * std::cos(.19f * z));
        switch (id) {
        case 0: return hill * .65f + rim;
        case 1:
            return 1 + glm::clamp((4 - z) * .23f, 0.f, 4.f) + std::max(0.f, std::abs(x) - 6) * .29f + rim
                - 2.5f * glm::smoothstep(5.f, 8.f, 10 - std::abs(z - 10));
        case 2: {
            // Pull the bank behind the undercut at the southern end of the scan.
            float ledge = glm::smoothstep(16.f, 23.f, z) * (1 - glm::smoothstep(30.f, 37.f, z));
            return 12 + hill * .7f
                - 19 * glm::smoothstep(5.f - 1.5f * ledge, 10.f - 2.1f * ledge, x + 3 * sinf(z * .21f) + .012f * z * z);
        }
        case 3:
            return 1 + hill * .35f + rim + std::max(0.f, -z - 18) * .25f - 2.8f * (1 - glm::smoothstep(3.f, 6.f, std::abs(z - 11)));
        default: {
            float bank = -2 + glm::smoothstep(3.f, 26.f, std::abs(x + 3 * std::sin(z * .13f))) * (16 + hill * 2) + rim;
            return glm::mix(std::min(bank, 12.24f), bank, glm::smoothstep(2.f, 5.f, std::abs(z)));
        }
        }
    }

    // Heights follow the walking surfaces, not the riverbeds below the imported
    // bridges. The elevated railway can still be crossed through its arches.
    float NavigationFloor(int id, float x, float z, float eyeY) {
        float floor = std::max(.1f, TerrainHeight(id, x, z));
        if (id == 1 && std::abs(x) < 1.65f && std::abs(z - 10) < 6.2f) {
            float t = (z - 10) / 6.2f;
            floor   = std::max(floor, 1.93f - .68f * t * t);
        } else if (id == 3 && std::abs(x) < 1.75f && std::abs(z - 11) < 8.f) {
            floor = std::max(floor, 2.65f - .19f * std::abs(z - 11));
        } else if (id == 4 && eyeY >= 12.34f && std::abs(z) < 2.9f && std::abs(x) < 56.f) {
            floor = std::max(floor, 12.65f);
        } else if (id == 5 && std::abs(z - 8) < 2.f) {
            float center = 9 + 9 * sinf(8 * .020f) + 3 * sinf(8 * .058f);
            float t      = (x - center) / (10.2f + .7f * sinf(8 * .027f));
            if (std::abs(t) < 1.f) floor = std::max(floor, 3.32f - .65f * t * t);
        }
        return floor;
    }

    std::vector<int> BuildLocation(int id, Engine::Scene & land, Engine::Scene & water) {
        if (id == 5) {
            land  = Engine::LoadScene("assets/scenes/rivermeadow/landscape.yaml");
            water = Engine::LoadScene("assets/scenes/rivermeadow/river.yaml");
            if (land.Models.empty() || water.Models.empty()) throw std::runtime_error("Missing Rivermeadow assets");
            // Span the low parts of both banks without leaving strips of dry riverbed.
            for (auto & model : water.Models)
                for (auto & p : model.Mesh.Positions) {
                    float center = 9 + 9 * sinf(p.z * .020f) + 3 * sinf(p.z * .058f);
                    p.x          = center + 1.55f * (p.x - center);
                }
            World w(land, id);
            w.rivermeadow();
            return std::move(w.detailTypes);
        }
        World w(land, id);
        w.terrain();
        w.garden();
        switch (id) {
        case 0: w.field(); break;
        case 1: w.shrine(); break;
        case 2: w.coast(); break;
        case 3: w.village(); break;
        case 4: w.railway(); break;
        }
        if (id == 1 || id == 4) w.fallingLeaves();
        if (id != 0) Brush { water }.quad({ -455, 0, -455 }, { -455, 0, 455 }, { 455, 0, 455 }, { 455, 0, -455 }, ivory);
        return std::move(w.detailTypes);
    }
} // namespace VCX::Labs::NPRScene
