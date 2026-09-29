#include <algorithm>
#include <random>
#include <vector>
#include <spdlog/spdlog.h>

#include "Labs/1-Drawing2D/tasks.h"

using VCX::Labs::Common::ImageRGB;

namespace VCX::Labs::Drawing2D {
    /******************* 1.Image Dithering *****************/
    void DitheringThreshold(
        ImageRGB &       output,
        ImageRGB const & input) {
        for (std::size_t x = 0; x < input.GetSizeX(); ++x)
            for (std::size_t y = 0; y < input.GetSizeY(); ++y) {
                glm::vec3 color = input.At(x, y);
                output.At(x, y) = {
                    color.r > 0.5 ? 1 : 0,
                    color.g > 0.5 ? 1 : 0,
                    color.b > 0.5 ? 1 : 0,
                };
            }
    }

    void DitheringRandomUniform(
        ImageRGB &       output,
        ImageRGB const & input) {
        // your code here:
        static std::mt19937 gen(std::random_device{}());
        static std::uniform_real_distribution<float> dist(-0.5f, 0.5f);

        for (std::size_t x = 0; x < input.GetSizeX(); ++x)
            for (std::size_t y = 0; y < input.GetSizeY(); ++y) {
                glm::vec3 color = input.At(x, y);
                float noise = dist(gen);
                output.At(x, y) = {
                    (color.r+noise) > 0.5 ? 1 : 0,
                    (color.g+noise) > 0.5 ? 1 : 0,
                    (color.b+noise) > 0.5 ? 1 : 0,
                };
            }

    }

    void DitheringRandomBlueNoise(
        ImageRGB &       output,
        ImageRGB const & input,
        ImageRGB const & noise) {
        // your code here:
        for (std::size_t x = 0; x < input.GetSizeX(); ++x)
            for (std::size_t y = 0; y < input.GetSizeY(); ++y) {
                glm::vec3 color = input.At(x, y);
                glm::vec3 noise_color = noise.At(x, y);//数值0-1，要减去0.5
                output.At(x, y) = {
                    (color.r+noise_color.r-0.5) > 0.5 ? 1 : 0,
                    (color.g+noise_color.g-0.5) > 0.5 ? 1 : 0,
                    (color.b+noise_color.b-0.5) > 0.5 ? 1 : 0,
                };
            }
    }

    void DitheringOrdered(
        ImageRGB &       output,
        ImageRGB const & input) {
        // your code here:
        int order[3][3] = {{6,8,4},{1,0,3},{5,2,7}};
        for (std::size_t x = 0; x < input.GetSizeX(); ++x)
            for (std::size_t y = 0; y < input.GetSizeY(); ++y) {
                glm::vec3 color = input.At(x, y);
                //0-1变成0-9
                int r = static_cast<int>(color.r * 9.0 + 0.5);
                int g = static_cast<int>(color.g * 9.0 + 0.5);
                int b = static_cast<int>(color.b * 9.0 + 0.5);
                for(int dy = 0;dy < 3;dy++){
                    for(int dx = 0;dx < 3;dx++){
                        int d = order[dy][dx];
                        output.At(x*3+dx, y*3+dy) = {
                            r > d ? 1 : 0,
                            g > d ? 1 : 0,
                            b > d ? 1 : 0,
                        };
                    }
                }
            }
    }

    void DitheringErrorDiffuse(
        ImageRGB &       output,
        ImageRGB const & input) {
        // your code here:
        std::size_t width  = input.GetSizeX();
        std::size_t height = input.GetSizeY();
        std::vector<glm::vec3>buffer(width*height);
        for (std::size_t y = 0; y < height; ++y)
            for (std::size_t x = 0; x < width; ++x) {
                buffer[y*width+x] = input.At(x,y);
            }
        
        for (std::size_t y = 0; y < height; ++y)
            for (std::size_t x = 0; x < width; ++x) {
                glm::vec3 color = buffer[y*width+x];
                glm::vec3 result = {
                color.r > 0.5f ? 1.0f : 0.0f,
                color.g > 0.5f ? 1.0f : 0.0f,
                color.b > 0.5f ? 1.0f : 0.0f,
                };
                output.At(x,y) = result;
                glm::vec3 error =  color - result;
                if (x + 1 < width) {
                buffer[y * width + (x + 1)]
                    += error * (7.0f / 16.0f);
                }

                if (y + 1 < height) {
                    if (x > 0) {
                        buffer[(y + 1) * width + (x - 1)] += error * (3.0f / 16.0f);
                    }

                    buffer[(y + 1) * width + x] += error * (5.0f / 16.0f);

                    if (x + 1 < width) {
                        buffer[(y + 1) * width + (x + 1)] += error * (1.0f / 16.0f);
                    }
                }
            }
    }

    /******************* 2.Image Filtering *****************/
    void Blur(
        ImageRGB &       output,
        ImageRGB const & input) {
        // your code here:
        int width  = static_cast<int>(input.GetSizeX());
        int height = static_cast<int>(input.GetSizeY());
        float kernel[3][3] = {{1,1,1},{1,1,1},{1,1,1}};
        for (int x = 0; x < width; ++x)
            for (int y = 0; y < height; ++y) {
                glm::vec3 result(0.0);
                float count = 0;
                for(int dy = -1;dy <= 1;dy++){
                    for(int dx = -1;dx <= 1;dx++){
                        if(x+dx<0||x+dx>=width||y+dy<0||y+dy>=height){
                            continue;
                        }
                        else{
                            result += input.At(x+dx,y+dy)*kernel[dy+1][dx+1];
                            count+=kernel[dy+1][dx+1];
                        }
                    }
                }
                output.At(x,y) = result / count;
            }
    }

    void Edge(
        ImageRGB &       output,
        ImageRGB const & input) {
        // your code here:
        int width  = static_cast<int>(input.GetSizeX());
        int height = static_cast<int>(input.GetSizeY());
        float kernel[3][3] = {{0,1,0},{1,-4,1},{0,1,0}};
        for (int x = 0; x < width; ++x)
            for (int y = 0; y < height; ++y) {
                glm::vec3 result(0.0);
                for(int dy = -1;dy <= 1;dy++){
                    for(int dx = -1;dx <= 1;dx++){
                        if(x+dx<0||x+dx>=width||y+dy<0||y+dy>=height){
                            continue;
                        }
                        else{
                            result += input.At(x+dx,y+dy)*kernel[dy+1][dx+1];
                            ;
                        }
                    }
                }
                output.At(x,y) = result;
            }
    }

    /******************* 3. Image Inpainting *****************/
    void Inpainting(
        ImageRGB &         output,
        ImageRGB const &   inputBack,
        ImageRGB const &   inputFront,
        const glm::ivec2 & offset) {
        output             = inputBack;
        std::size_t width  = inputFront.GetSizeX();
        std::size_t height = inputFront.GetSizeY();
        glm::vec3 * g      = new glm::vec3[width * height];
        memset(g, 0, sizeof(glm::vec3) * width * height);
        // set boundary condition
        for (std::size_t y = 0; y < height; ++y) {
            // set boundary for (0, y), your code: g[y * width] = ?
            g[y * width] = inputBack.At(offset.x,offset.y+y) - inputFront.At(0,y);
            // set boundary for (width - 1, y), your code: g[y * width + width - 1] = ?
            g[y * width + width - 1] = inputBack.At(offset.x + width,offset.y+y) - inputFront.At(width-1,y);
        }
        for (std::size_t x = 0; x < width; ++x) {
            // set boundary for (x, 0), your code: g[x] = ?
            g[x] = inputBack.At(offset.x+x,offset.y) - inputFront.At(x,0);
            // set boundary for (x, height - 1), your code: g[(height - 1) * width + x] = ?
            g[(height - 1) * width + x] = inputBack.At(offset.x+x,offset.y + height) - inputFront.At(x,height-1);
        }

        // Jacobi iteration, solve Ag = b
        for (int iter = 0; iter < 8000; ++iter) {
            for (std::size_t y = 1; y < height - 1; ++y)
                for (std::size_t x = 1; x < width - 1; ++x) {
                    g[y * width + x] = (g[(y - 1) * width + x] + g[(y + 1) * width + x] + g[y * width + x - 1] + g[y * width + x + 1]);
                    g[y * width + x] = g[y * width + x] * glm::vec3(0.25);
                }
        }

        for (std::size_t y = 0; y < inputFront.GetSizeY(); ++y)
            for (std::size_t x = 0; x < inputFront.GetSizeX(); ++x) {
                glm::vec3 color = g[y * width + x] + inputFront.At(x, y);
                output.At(x + offset.x, y + offset.y) = color;
            }
        delete[] g;
    }

    /******************* 4. Line Drawing *****************/
    void DrawLine(
        ImageRGB &       canvas,
        glm::vec3 const  color,
        glm::ivec2 const p0,
        glm::ivec2 const p1) {
        // your code here:
        int x = p0.x;
        int y = p0.y;
        int dx = std::abs(p1.x - p0.x);
        int dy = std::abs(p1.y - p0.y);
        int sx = x < p1.x ? 1 : -1;
        int sy = y < p1.y ? 1 : -1;

        int err = dx - dy;

        int width  = static_cast<int>(canvas.GetSizeX());
        int height = static_cast<int>(canvas.GetSizeY());

        while (true) {
            if (x >= 0 && x < width && y >= 0 && y < height) {
                canvas.At(x, y) = color;
            }
            if (x == p1.x && y == p1.y) {
                break;
            }
            int e2 = 2 * err;
            if (e2 > -dy) {
                err -= dy;
                x += sx;
            }
            if (e2 < dx) {
                err += dx;
                y += sy;
            }
        }
    }

    /******************* 5. Triangle Drawing *****************/
    int max(int a,int b,int c){
        return (a > b ? a : b) > c ? (a > b ? a : b) : c;
    }
    int min(int a,int b,int c){
        return (a < b ? a : b) < c ? (a < b ? a : b) : c;
    }
    void DrawTriangleFilled(
        ImageRGB &       canvas,
        glm::vec3 const  color,
        glm::ivec2 const p0,
        glm::ivec2 const p1,
        glm::ivec2 const p2) {
        // your code here:
        int width  = static_cast<int>(canvas.GetSizeX());
        int height = static_cast<int>(canvas.GetSizeY());
        glm::vec2 points[3] = {p0,p1,p2};
        int maxy = height-1 < max(p0.y,p1.y,p2.y) ? height-1 : max(p0.y,p1.y,p2.y);
        int miny = 0 > min(p0.y,p1.y,p2.y) ? 0 : min(p0.y,p1.y,p2.y);
        for(int y = miny;y <= maxy;y++){
            float intersections[3];
            int count = 0;
            for (int i = 0; i < 3; ++i) {
                glm::ivec2 a = points[i];
                glm::ivec2 b = points[(i + 1) % 3];
                if (a.y > b.y) {
                    std::swap(a, b);
                }
                if (a.y == b.y) {
                    continue;
                }
                if (y < a.y || y >= b.y) {
                    continue;
                }
                float t = float(y - a.y) / float(b.y - a.y);
                intersections[count++] = a.x + t * (b.x - a.x);
            }
            if (count < 2) {
                continue;
            }

            float left  = std::min(intersections[0], intersections[1]);
            float right = std::max(intersections[0], intersections[1]);

            int startX = std::max(0, static_cast<int>(std::ceil(left)));
            int endX = std::min(width - 1,static_cast<int>(std::floor(right)));
            for (int x = startX; x <= endX; ++x) {
                canvas.At(x, y) = color;
            }
        }
    }

    /******************* 6. Image Supersampling *****************/
    void Supersample(
        ImageRGB &       output,
        ImageRGB const & input,
        int              rate) {
        int inW = static_cast<int>(input.GetSizeX());
        int inH = static_cast<int>(input.GetSizeY());
        int outW = static_cast<int>(output.GetSizeX());
        int outH = static_cast<int>(output.GetSizeY());

        if (rate <= 0 || inW == 0 || inH == 0 ||
            outW == 0 || outH == 0) {
            return;
        }

        float scaleX = float(inW) / outW;
        float scaleY = float(inH) / outH;

        for (int y = 0; y < outH; ++y) {
            for (int x = 0; x < outW; ++x) {
                glm::vec3 sum(0.0f);
                for (int dy = 0; dy < rate; ++dy) {
                    for (int dx = 0; dx < rate; ++dx) {
                        float sx = (x + (dx + 0.5f) / rate) * scaleX - 0.5f;
                        float sy = (y + (dy + 0.5f) / rate) * scaleY - 0.5f;
                        sx = std::clamp(sx, 0.0f, float(inW - 1));
                        sy = std::clamp(sy, 0.0f, float(inH - 1));

                        int x0 = static_cast<int>(sx);
                        int y0 = static_cast<int>(sy);
                        int x1 = std::min(x0 + 1, inW - 1);
                        int y1 = std::min(y0 + 1, inH - 1);
                        float tx = sx - x0;
                        float ty = sy - y0;

                        glm::vec3 top = input.At(x0, y0) * (1.0f - tx)
                                      + input.At(x1, y0) * tx;
                        glm::vec3 bottom = input.At(x0, y1) * (1.0f - tx)
                                         + input.At(x1, y1) * tx;
                        sum += top * (1.0f - ty) + bottom * ty;
                    }
                }
                output.At(x, y) = sum / (float(rate) * rate);
            }
        }
    }

    /******************* 7. Bezier Curve *****************/
    // Note: Please finish the function [DrawLine] before trying this part.
    glm::vec2 CalculateBezierPoint(
        std::span<glm::vec2> points,
        float const          t) {
        // your code here:
        if(points.empty())return glm::vec2 {0, 0};
        std::vector<glm::vec2>p(points.begin(),points.end());
        int n = p.size();
        for(int i = 0;i < n-1;i++){
            for(int j = 0;j < n-i-1;j++){
                p[j] = (1-t)*p[j]+t*p[j+1];
            }
        }
        return p[0];
    }
} // namespace VCX::Labs::Drawing2D
