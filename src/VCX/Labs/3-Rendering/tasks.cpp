#include "Labs/3-Rendering/tasks.h"

namespace VCX::Labs::Rendering {

    glm::vec4 GetTexture(Engine::Texture2D<Engine::Formats::RGBA8> const & texture, glm::vec2 const & uvCoord) {
        if (texture.GetSizeX() == 1 || texture.GetSizeY() == 1) return texture.At(0, 0);
        glm::vec2 uv      = glm::fract(uvCoord);
        uv.x              = uv.x * texture.GetSizeX() - .5f;
        uv.y              = uv.y * texture.GetSizeY() - .5f;
        std::size_t xmin  = std::size_t(glm::floor(uv.x) + texture.GetSizeX()) % texture.GetSizeX();
        std::size_t ymin  = std::size_t(glm::floor(uv.y) + texture.GetSizeY()) % texture.GetSizeY();
        std::size_t xmax  = (xmin + 1) % texture.GetSizeX();
        std::size_t ymax  = (ymin + 1) % texture.GetSizeY();
        float       xfrac = glm::fract(uv.x), yfrac = glm::fract(uv.y);
        return glm::mix(glm::mix(texture.At(xmin, ymin), texture.At(xmin, ymax), yfrac), glm::mix(texture.At(xmax, ymin), texture.At(xmax, ymax), yfrac), xfrac);
    }

    glm::vec4 GetAlbedo(Engine::Material const & material, glm::vec2 const & uvCoord) {
        glm::vec4 albedo       = GetTexture(material.Albedo, uvCoord);
        glm::vec3 diffuseColor = albedo;
        return glm::vec4(glm::pow(diffuseColor, glm::vec3(2.2)), albedo.w);
    }

    /******************* 1. Ray-triangle intersection *****************/
    bool IntersectTriangle(Intersection & output, Ray const & ray, glm::vec3 const & p1, glm::vec3 const & p2, glm::vec3 const & p3) {
        // your code here
        glm::vec3 E1 = p2 - p1;
        glm::vec3 E2 = p3 - p1;

        glm::vec3 P = glm::cross(ray.Direction, E2);
        float det = glm::dot(E1, P);
        if (glm::abs(det) < EPS2) return false;
        float invDet = 1.0f / det;
        glm::vec3 S = ray.Origin - p1;
        float u = glm::dot(S, P) * invDet;
        if (u < 0.0f || u > 1.0f) return false;
        glm::vec3 Q = glm::cross(S, E1);
        float v = glm::dot(ray.Direction, Q) * invDet;
        if (v < 0.0f || u + v > 1.0f) return false;
        float t = glm::dot(E2, Q) * invDet;
        if (t <= 0.0f) return false;
        output = { t, u, v };
        return true;
    }

    glm::vec3 RayTrace(const RayIntersector & intersector, Ray ray, int maxDepth, bool enableShadow) {
        glm::vec3 color(0.0f);
        glm::vec3 weight(1.0f);

        for (int depth = 0; depth < maxDepth; depth++) {
            auto rayHit = intersector.IntersectRay(ray);
            if (! rayHit.IntersectState) return color;
            const glm::vec3 pos       = rayHit.IntersectPosition;
            const glm::vec3 n         = glm::normalize(rayHit.IntersectNormal);
            const glm::vec3 kd        = rayHit.IntersectAlbedo;
            const glm::vec3 ks        = rayHit.IntersectMetaSpec;
            const float     alpha     = rayHit.IntersectAlbedo.w;
            const float     shininess = rayHit.IntersectMetaSpec.w * 256;

            glm::vec3 result(0.0f);
            /******************* 2. Whitted-style ray tracing *****************/
            // your code here
            ray.Direction = glm::normalize(ray.Direction);
            glm::vec3 viewDir = -ray.Direction;
            result = intersector.InternalScene->AmbientIntensity * kd;

            auto isOccluded = [&](glm::vec3 direction, float maxDistance) {
                direction = glm::normalize(direction);
                Ray shadowRay(pos, direction);

                while (true) {
                    auto hit = intersector.IntersectRay(shadowRay);
                    if (!hit.IntersectState) return false;

                    float distance = glm::dot(hit.IntersectPosition - pos, direction);
                    if (maxDistance >= 0.0f && distance >= maxDistance) return false;
                    if (hit.IntersectAlbedo.w >= 0.2f) return true;

                    // Continue past transparent surfaces; IntersectRay filters t < EPS1.
                    shadowRay.Origin = hit.IntersectPosition;
                }
            };
            for (const Engine::Light & light : intersector.InternalScene->Lights) {
                glm::vec3 l;
                float     attenuation;
                /******************* 3. Shadow ray *****************/
                if (light.Type == Engine::LightType::Point) {
                    l           = light.Position - pos;
                    attenuation = 1.0f / glm::dot(l, l);
                    if (enableShadow) {
                        // your code here
                        if (isOccluded(l, glm::length(l)))continue;
                    }
                } else if (light.Type == Engine::LightType::Directional) {
                    l           = light.Direction;
                    attenuation = 1.0f;
                    if (enableShadow) {
                        // your code here
                        if (isOccluded(l, -1.0f))continue;
                    }
                }

                /******************* 2. Whitted-style ray tracing *****************/
                // your code here
                glm::vec3 lightDir = glm::normalize(l);
                float diffuseFactor = glm::dot(n, lightDir);
                if (diffuseFactor <= 0.0f)continue;
                glm::vec3 reflectedLight = glm::reflect(-lightDir, n);
                float specularAngle = glm::max(
                    glm::dot(reflectedLight, viewDir),
                    0.0f
                );
                float specularFactor = specularAngle > 0.0f
                    ? glm::pow(specularAngle, shininess)
                    : 0.0f;
                result += light.Intensity * attenuation
                        * (kd * diffuseFactor + ks * specularFactor);
            }

            if (alpha < 0.9) {
                // refraction
                // accumulate color
                glm::vec3 R = alpha * glm::vec3(1.0f);
                color += weight * R * result;
                weight *= glm::vec3(1.0f) - R;

                // generate new ray
                ray = Ray(pos, ray.Direction);
            } else {
                // reflection
                // accumulate color
                glm::vec3 R = ks * glm::vec3(0.5f);
                color += weight * (glm::vec3(1.0f) - R) * result;
                weight *= R;

                // generate new ray
                glm::vec3 out_dir = ray.Direction - glm::vec3(2.0f) * n * glm::dot(n, ray.Direction);
                ray               = Ray(pos, out_dir);
            }
        }

        return color;
    }
} // namespace VCX::Labs::Rendering
