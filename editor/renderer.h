// renderer.h - OpenGL 3.3 preview renderer for the studio (PBR, studio/outdoor IBL,
// clear-coat paint, floor reflection, soft shadows, bloom, ACES)
#pragma once
#include "../core/vehgen.h"
#include <vector>
#include <string>

struct Camera {
    float yaw = 0.80f, pitch = 0.13f, dist = 9.6f;
    float target[3] = {0, 0.55f, 0};
    float fov = 32.f;   // degrees (vertical)
    float shiftX = 0;   // lens shift in NDC (centres the car in the free area between panels)
};

struct RenderSettings {
    int env = 0;            // 0 studio, 1 outdoor (Toscana afternoon), 2 night street
    bool lightsOn = false;
    bool brake = false;
    float doors = 0, hood = 0, trunk = 0;   // 0..1 open
    float wheelSpin = 0;
    float exposure = 1.0f;
    bool floorReflection = true;
    float wheelSteer = 0;
    bool wire = false;
    float highlight = 0;    // 0..1 tint on vertices marked with uv.x = 1 (the picked region)
};

// ray through a window pixel (px, py in [0, w) x [0, h), top-left origin)
void cameraRay(const Camera& cam, float w, float h, float px, float py, float origin[3], float dir[3]);

class Renderer {
public:
    bool init(std::string* err);
    void shutdown();
    void setVehicle(const vg::VehicleMesh& m);
    void setMaterials(const std::vector<vg::Material>& mats);
    // renders into the given framebuffer (0 = window) at w x h
    void render(int w, int h, const Camera& cam, const RenderSettings& rs, unsigned targetFbo = 0);
    // offscreen render, returns RGBA8 pixels (top-down)
    bool renderToPixels(int w, int h, const Camera& cam, const RenderSettings& rs, std::vector<unsigned char>& rgba);
    // small render into a texture (for UI preset cards); returns GL texture id
    unsigned renderThumbnail(const vg::VehicleMesh& m, int w, int h, const Camera& cam, int env);
    void setEnv(int env);
    float vehicleLength() const { return bmax_[2] - bmin_[2]; }
    float vehicleHeight() const { return bmax_[1]; }

private:
    struct GPUPart {
        unsigned vao = 0, vbo = 0, ibo = 0;
        std::vector<vg::Submesh> subs;
        std::vector<float> section;   // 4 per submesh: radii and width of round detail (tyre, disc)
        int kind = 0;
        float pivot[3], axis[3], openAngle = 0;
        bool left = false;
    };
    std::vector<GPUPart> parts_, wheel_, wheelRear_;
    std::vector<int> matKind_, detail_;
    unsigned detailTex_[16] = {};
    vg::WheelInstance wheels_[4];
    std::vector<vg::Material> mats_;
    float bmin_[3] = {-1, 0, -2}, bmax_[3] = {1, 1.4f, 2};
    unsigned progPBR_ = 0, progGround_ = 0, progShadow_ = 0, progEnvBake_ = 0, progPrefilter_ = 0, progLUT_ = 0,
             progPost_ = 0, progBright_ = 0, progBlur_ = 0, progSky_ = 0;
    unsigned envCube_ = 0, envSpec_ = 0, brdfLUT_ = 0, quadVAO_ = 0, groundVAO_ = 0, groundVBO_ = 0;
    unsigned shadowFBO_ = 0, shadowTex_ = 0;
    int envBaked_ = -1;
    // HDR targets
    unsigned msFBO_ = 0, msColor_ = 0, msDepth_ = 0, resFBO_ = 0, resTex_ = 0, bloomFBO_[2] = {0, 0}, bloomTex_[2] = {0, 0};
    int tw_ = 0, th_ = 0;
    void ensureTargets(int w, int h);
    void bakeEnv(int env);
    void drawScene(const float* view, const float* proj, const float* camPos, const RenderSettings& rs, const float* lightVP,
                   bool reflection);
    void drawParts(unsigned prog, bool transparentPass, const RenderSettings& rs, bool mirrorY, bool shadowPass);
    void partMatrix(const GPUPart& p, const RenderSettings& rs, float* m) const;
    void uploadPart(GPUPart& g, const vg::Part& p);
    void freeParts();
};
