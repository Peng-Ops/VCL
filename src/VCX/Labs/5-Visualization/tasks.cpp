#include "Labs/5-Visualization/tasks.h"

#include <numbers>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

using VCX::Labs::Common::ImageRGB;
namespace VCX::Labs::Visualization {

    struct CoordinateStates {
        // your code here
        static constexpr int Count = 7;
        static constexpr float Left = 0.085f, Right = 0.915f;
        static constexpr float Top = 0.20f, Bottom = 0.80f;
        using Row = std::array<float, Count>;

        std::vector<Row> rows;
        Row minimum {}, maximum {};
        std::array<glm::vec2, Count> brushes {};
        std::size_t width = 0, height = 0;
        bool painted = false;

        CoordinateStates() { Reset(); }

        static Row Values(Car const & car) {
            return { car.mileage, static_cast<float>(car.cylinders),
                     car.displacement, car.horsepower, car.weight,
                     car.acceleration, static_cast<float>(car.year) };
        }

        void Reset() {
            for (auto & brush : brushes) brush = glm::vec2(0.0f, 1.0f);
        }

        bool UpdateData(std::vector<Car> const & data) {
            std::vector<Row> next;
            for (auto const & car : data) next.push_back(Values(car));
            if (rows == next) return false;
            rows = std::move(next);
            minimum = maximum = rows.empty() ? Row {} : rows[0];
            for (auto const & row : rows) {
                for (int j = 0; j < Count; ++j) {
                    minimum[j] = std::min(minimum[j], row[j]);
                    maximum[j] = std::max(maximum[j], row[j]);
                }
            }
            Reset();
            return true;
        }

        static float X(int axis) { return Left + axis * (Right - Left) / (Count - 1); }
        static float Y(float t) { return Bottom - t * (Bottom - Top); }
        static float FromY(float y) { return std::clamp((Bottom - y) / (Bottom - Top), 0.0f, 1.0f); }

        static glm::vec3 Color(float t) {
            return glm::mix(glm::vec3(0.12f, 0.36f, 0.80f), glm::vec3(0.95f, 0.35f, 0.10f), t);
        }

        float Normalize(float value, int axis) const {
            float range = maximum[axis] - minimum[axis];
            return range > 0 ? std::clamp((value - minimum[axis]) / range, 0.0f, 1.0f) : 0.5f;
        }

        static int HitAxis(glm::vec2 pos) {
            if (pos.y < Top - 0.02f || pos.y > Bottom + 0.02f) return -1;
            for (int j = 0; j < Count; ++j)
                if (std::abs(pos.x - X(j)) < 0.025f) return j;
            return -1;
        }

        bool UpdateInteraction(InteractProxy const & proxy) {
            bool changed = false;
            if (proxy.IsDragging()) {
                glm::vec2 start = proxy.DraggingStartPoint();
                int axis = HitAxis(start);
                if (axis >= 0) {
                    float a = FromY(start.y), b = FromY(proxy.MousePos().y);
                    glm::vec2 range(std::min(a, b), std::max(a, b));
                    changed = brushes[axis].x != range.x || brushes[axis].y != range.y;
                    brushes[axis] = range;
                }
            }
            if (proxy.IsHovering() && (proxy.IsClicking() || proxy.IsClicking(false))) {
                int axis = HitAxis(proxy.MousePos());
                if (proxy.IsClicking(false)) {
                    Reset();
                    changed = true;
                } else if (axis >= 0) {
                    brushes[axis] = glm::vec2(0.0f, 1.0f);
                    changed = true;
                }
            }
            return changed;
        }

        bool Selected(Row const & row) const {
            for (int j = 0; j < Count; ++j) {
                float t = Normalize(row[j], j);
                if (t < brushes[j].x || t > brushes[j].y) return false;
            }
            return true;
        }

        static std::string Number(float value) {
            char text[32];
            std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(value));
            return text;
        }

        void Paint(ImageRGB & canvas) const {
            SetBackGround(canvas, glm::vec4(1.0f));
            glm::vec4 ink(0.15f, 0.18f, 0.23f, 1.0f);
            PrintText(canvas, ink, {0.5f, 0.04f}, 0.040f, "Cars: Parallel Coordinates");
            if (rows.empty()) {
                PrintText(canvas, ink, {0.5f, 0.5f}, 0.025f, "No data");
                return;
            }

            for (int k = 0; k <= 4; ++k)
                DrawLine(canvas, {0.91f, 0.92f, 0.94f, 1},
                         {Left, Y(k / 4.0f)}, {Right, Y(k / 4.0f)}, 1.0f);

            std::size_t selected = 0;
            for (auto const & row : rows) if (Selected(row)) ++selected;

            for (int pass = 0; pass < 2; ++pass) {
                for (auto const & row : rows) {
                    bool active = Selected(row);
                    if (active != (pass == 1)) continue;
                    glm::vec4 color = active ? glm::vec4(Color(Normalize(row[0], 0)), 0.40f)
                                            : glm::vec4(0.65f, 0.68f, 0.72f, 0.10f);
                    for (int j = 0; j < Count - 1; ++j)
                        DrawLine(canvas, color, {X(j), Y(Normalize(row[j], j))},
                                 {X(j + 1), Y(Normalize(row[j + 1], j + 1))}, 1.0f);
                }
            }

            std::array<std::string, Count> names {
                "MPG", "Cylinders", "Displacement", "Horsepower", "Weight", "Accel. time", "Year"
            };
            std::array<std::string, Count> units {
                "mi/gal", "count", "cu.in.", "hp", "lb", "seconds", "year code"
            };
            for (int j = 0; j < Count; ++j) {
                float x = X(j);
                DrawLine(canvas, ink, {x, Top}, {x, Bottom}, 1.5f);
                PrintText(canvas, ink, {x, 0.12f}, 0.024f, names[j]);
                PrintText(canvas, ink, {x, 0.15f}, 0.020f, units[j]);
                for (int k = 0; k <= 4; ++k) {
                    float t = k / 4.0f, y = Y(t);
                    DrawLine(canvas, ink, {x - 0.005f, y}, {x + 0.005f, y}, 1.0f);
                    PrintText(canvas, ink, {x, y + 0.016f}, 0.020f,
                              Number(minimum[j] + t * (maximum[j] - minimum[j])));
                }
                if (brushes[j].x > 0.0f || brushes[j].y < 1.0f) {
                    float y = Y(brushes[j].y);
                    float h = Y(brushes[j].x) - y;
                    DrawFilledRect(canvas, {0.15f, 0.50f, 0.85f, 0.22f}, {x - 0.012f, y}, {0.024f, h});
                    DrawRect(canvas, {0.10f, 0.35f, 0.70f, 1}, {x - 0.012f, y}, {0.024f, h}, 1.5f);
                }
            }

            PrintText(canvas, ink, {0.5f, 0.075f}, 0.024f,
                      "Selected: " + std::to_string(selected) + " / " + std::to_string(rows.size()));
            for (int i = 0; i < 100; ++i) {
                float t = i / 99.0f;
                DrawFilledRect(canvas, glm::vec4(Color(t), 1), {0.35f + 0.30f * i / 100.0f, 0.88f}, {0.0031f, 0.015f});
            }
            PrintText(canvas, ink, {0.25f, 0.887f}, 0.023f, "Lower MPG");
            PrintText(canvas, ink, {0.75f, 0.887f}, 0.023f, "Higher MPG");
            PrintText(canvas, ink, {0.5f, 0.935f}, 0.023f,
                      "Drag on an axis to filter; click an axis to clear it.");
            PrintText(canvas, ink, {0.5f, 0.965f}, 0.023f,
                      "Filters combine with AND. Right-click to reset all.");
        }
    };

    bool PaintParallelCoordinates(Common::ImageRGB & input, InteractProxy const & proxy, std::vector<Car> const & data, bool force) {
        // your code here
        // for example: 
        //   static CoordinateStates states(data);
        //   SetBackGround(input, glm::vec4(1));
        //   ...
        static CoordinateStates states;
        bool changed = states.UpdateData(data);
        changed = states.UpdateInteraction(proxy) || changed;
        bool resized = states.width != input.GetSizeX() || states.height != input.GetSizeY();
        if (! force && ! changed && ! resized && states.painted) return false;
        states.Paint(input);
        states.width = input.GetSizeX();
        states.height = input.GetSizeY();
        states.painted = true;
        return true;
    }

    void LIC(ImageRGB & output, Common::ImageRGB const & noise, VectorField2D const & field, int const & step) {
        // your code here
        int width = static_cast<int>(noise.GetSizeX());
        int height = static_cast<int>(noise.GetSizeY());
        if (step <= 0 || width == 0 || height == 0) {
            output = noise;
            return;
        }
        output = ImageRGB(width, height);

        auto inside = [&](glm::vec2 p) {
            return p.x >= 0 && p.x <= width - 1 && p.y >= 0 && p.y <= height - 1;
        };

        auto sample = [&](auto const & image, glm::vec2 p) {
            int x0 = static_cast<int>(p.x), y0 = static_cast<int>(p.y);
            int x1 = std::min(x0 + 1, width - 1);
            int y1 = std::min(y0 + 1, height - 1);
            float tx = p.x - x0, ty = p.y - y0;
            return glm::mix(glm::mix(image.At(x0, y0), image.At(x1, y0), tx),
                            glm::mix(image.At(x0, y1), image.At(x1, y1), tx), ty);
        };

        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                glm::vec3 sum = noise.At(x, y);
                int samples = 1;
                for (float sign : {-1.0f, 1.0f}) {
                    glm::vec2 p(x, y);
                    for (int i = 0; i < step; ++i) {
                        glm::vec2 v = sample(field, p);
                        float length = glm::length(v);
                        if (! std::isfinite(length) || length <= 1e-8f) break;
                        glm::vec2 midpoint = p + sign * 0.5f * v / length;
                        if (! inside(midpoint)) break;
                        v = sample(field, midpoint);
                        length = glm::length(v);
                        if (! std::isfinite(length) || length <= 1e-8f) break;
                        glm::vec2 next = p + sign * v / length;
                        if (! inside(next)) break;
                        sum += sample(noise, next);
                        ++samples;
                        p = next;
                    }
                }
                output.At(x, y) = sum / static_cast<float>(samples);
            }
        }
    }
}; // namespace VCX::Labs::Visualization
