// renderer.h - OpenGL 3.3 preview renderer for the studio (PBR, studio/outdoor IBL,
// clear-coat paint, glossy floor, contact shadow and ambient occlusion, bloom, filmic tone curve)
#pragma once
#include "../core/vehgen.h"
#include "../core/vk_crash.h"
#include "../core/vk_motion.h"
#include "../core/vk_trace.h"
#include <array>
#include <memory>
#include <vector>
#include <string>

struct Camera {
    float yaw = 0.80f, pitch = 0.13f, dist = 9.6f;
    float target[3] = {0, 0.55f, 0};
    float fov = 32.f;   // degrees (vertical)
    float shiftX = 0;   // lens shift in NDC (centres the car in the free area between panels)
};

struct RenderSettings {
    int env = 0;            // 0 studio, 1 outdoor (Toscana afternoon), 2 night street, 3 mountain road in the morning, 4 scanned road (with its .vkit; else 3)
    bool lightsOn = false;
    bool brake = false;
    bool reverse = false;
    bool hazards = false;
    float doors = 0, hood = 0, trunk = 0;   // 0..1 open
    float wheelSpin = 0;
    float exposure = 1.0f;
    bool floorReflection = true;
    float wheelSteer = 0;
    bool wire = false;
    bool photo = false;     // vignette
    bool backs = false;     // sheet check: whatever shows its back is pink
    bool zebra = false;     // surface check: painted panels mirror parallel light bars and nothing else
    float roadTurn = 0;     // the scanned road and its sun turned about the car, in turns (.5: the light falls on the tail)
    float life = 0;         // 0 as new .. 1 a winter without a wash: dust, road film, chips, swirls (vk_life.h)
    float highlight = 0;    // 0..1 tint on vertices marked with uv.x = 1 (the picked region)
};

// ray through a window pixel (px, py in [0, w) x [0, h), top-left origin)
void cameraRay(const Camera& cam, float w, float h, float px, float py, float origin[3], float dir[3]);

class Renderer {
public:
    bool init(std::string* err);
    void shutdown();
    void setOpenness(const vg::CarOpenness& shut, const vg::CarOpenness* open = nullptr);      // for the car just given; without it reflections do not know the car
    void setVehicle(const vg::VehicleMesh& m);
    void setLife(const vg::CarLife& l);      // where the car just given gets dirty; RenderSettings::life says how much
    // a wrecked car: its parts with their damage paint, bent wheels, and the pieces that came off
    void setWreck(const vg::CrashMesh& w);
    void poseWreck(const float body[12], const std::vector<std::array<float, 12>>& off, const std::vector<std::array<float, 12>>& sway = {});      // rotation by rows, then shift; off: one per CrashMesh::off, sway: one per CrashMesh::hanging
    void moveLitter(const std::vector<vg::Vertex>& v);      // CrashMesh::litter as it lies now, in the world
    void poseCar(const vg::Rig* rig, const float body[12]);      // the car at work: where its simulation puts body, wheels and moving parts; nullptr: at rest
    void setMaterials(const std::vector<vg::Material>& mats);
    // renders into the given framebuffer (0 = window) at w x h
    void render(int w, int h, const Camera& cam, const RenderSettings& rs, unsigned targetFbo = 0);
    // offscreen render, returns RGBA8 pixels (top-down)
    bool renderToPixels(int w, int h, const Camera& cam, const RenderSettings& rs, std::vector<unsigned char>& rgba);
    // small render into a texture (for UI preset cards); returns GL texture id
    unsigned renderThumbnail(const vg::VehicleMesh& m, int w, int h, const Camera& cam, int env, unsigned char* pixels = nullptr);
    void setEnv(int env);
    void setFrames(int n) { frames_ = n > 0 ? n : frames_; }   // frames a still picture is averaged over (batch renders: fewer)
    double gpuMs() const { return gpuN_ ? gpuSum_ / gpuN_ : 0; }   // mean GPU time of the frames really drawn since the last reset
    void resetGpuMs() { gpuSum_ = 0; gpuN_ = 0; }
    float vehicleLength() const { return bmax_[2] - bmin_[2]; }
    float vehicleHeight() const { return bmax_[1]; }

private:
    // GPU timer queries, read back a few frames later so they never stall
    unsigned query_[4] = {}; bool queryDrew_[4] = {}; int queryAt_ = 0; double gpuSum_ = 0; int gpuN_ = 0;
    void gpuTimer(bool begin);
    struct GPUPart {
        unsigned obo[2] = {}; int open = 0;      // openness (vk_trace.h): shut, everything open; how many of the two are there
        unsigned lbo = 0; bool lifed = false;      // where it gets dirty (vk_life.h)
        unsigned vao = 0, vbo = 0, ibo = 0, dbo = 0;      // dbo: damage paint, wrecks only
        bool worn = false, tyre = false, plastic = false; int loose = -1, sway = -1;      // loose: which of the pieces that came off; sway: which of those that hang
        std::vector<vg::Submesh> subs;
        std::vector<float> section;   // 4 per submesh: radii and width of round detail (tyre, disc)
        int kind = 0;
        float pivot[3], axis[3], openAngle = 0;
        bool left = false;
    };
    std::vector<GPUPart> parts_, wheel_, wheelRear_;
    std::shared_ptr<vg::CarOpenness> kept_; std::vector<vg::Wipe> wipes_;
    float carTone_[3] = {.3f, .3f, .3f};
    std::vector<int> matKind_, detail_;
    unsigned detailTex_[32] = {}, toneTex_[32] = {};      // by DetailKind
    vg::WheelInstance wheels_[4];
    std::vector<vg::Material> mats_;
    float bmin_[3] = {-1, 0, -2}, bmax_[3] = {1, 1.4f, 2};
    float cabMin_[3] = {-0.7f, 0.9f, -1}, cabMax_[3] = {0.7f, 1.3f, 1};      // box of the windows
    unsigned progPBR_ = 0, progMirror_ = 0, progGround_ = 0, progShadow_ = 0, progContact_ = 0, progAO_ = 0, progAOBlur_ = 0, progEnvBake_ = 0,
             progPrefilter_ = 0, progSky_ = 0, progResolve_ = 0, progBright_ = 0, progBlur_ = 0, progPost_ = 0, progOut_ = 0;
    unsigned envCube_ = 0, envSpec_ = 0, brdfLUT_ = 0, quadVAO_ = 0, groundVAO_ = 0, groundVBO_ = 0;
    unsigned shadowFBO_ = 0, shadowTex_ = 0, heightFBO_ = 0, heightTex_ = 0, contactFBO_ = 0, contactTex_ = 0;
    float turnBaked_ = 0, roadTurn_ = 0; int envBaked_ = -1, envRes_ = 512, shadowRes_ = 2048, samples_ = 4;
    int frames_ = 32;       // a still picture is refined over this many frames
    bool low_ = false;      // software OpenGL
    // targets that follow the picture size (owned by fbos_ and texs_)
    std::vector<unsigned> fbos_, texs_;
    unsigned msFBO_ = 0, msColor_ = 0, resFBO_ = 0, resTex_ = 0, accFBO_ = 0, accTex_ = 0, aoDepthFBO_ = 0, aoDepth_ = 0, aoFBO_[2] = {}, aoTex_[2] = {},
             reflFBO_ = 0, reflTex_ = 0, reflH_ = 0, bloomFBO_[4] = {}, bloomTex_[4] = {};
    int tw_ = 0, th_ = 0;
    int still_ = 0;                          // frames averaged since something last changed
    std::vector<float> viewKey_, geomKey_;   // what the averaged picture and the shadow maps were made for
    enum Pass { P_DEPTH, P_OPAQUE, P_OPTICS, P_GLASS };   // P_DEPTH: opaque parts, depth only
    void ensureTargets(int w, int h);
    void bakeEnv(int env);
    unsigned panoTex_ = 0; bool panoGone_ = false; float pano_[4] = {}, roadSun_[3] = {0, 1, 0}, roadLight_[3] = {}, roadSky_[3] = {}, roadLit_[3] = {};      // the scanned road
    void loadRoad(); void roadUniforms(unsigned prog, const float* eye);
    void drawFrame(int w, int h, const Camera& cam, const RenderSettings& rs, int frame);
    void drawParts(unsigned prog, Pass pass, const RenderSettings& rs);
    void partMatrix(const GPUPart& p, const RenderSettings& rs, float* m) const;
    void uploadPart(GPUPart& g, const vg::Part& p);
    void uploadDamage(GPUPart& g, const std::vector<vg::DamagePaint>& d);
    bool wrecked_ = false, wheelOff_[4] = {}; float body_[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, wheelPose_[4][9] = {}, flat_[4] = {}, wheelR_[2] = {}; std::vector<std::array<float, 12>> offPose_, swayPose_, move_; std::vector<uint8_t> moves_; std::array<float, 12> wheelM_[4] = {}, hubM_[4] = {}; bool posed_ = false; int litter_ = -1;
    void freeParts();
    // the panes of the mirrors, found when a car is loaded; their picture is drawn only when somebody sits in it
    struct Pane { float c[3] = {}, n[3] = {}, hw = 0, hh = 0; int part = 0; bool inner = false; };
    std::vector<Pane> panes_; unsigned paneFBO_ = 0, paneTex_ = 0;
    void findPanes(const vg::VehicleMesh& m);
};
