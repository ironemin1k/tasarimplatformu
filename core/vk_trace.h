// vk_trace.h - light as it really runs: a path tracer over the module's own mesh. No graphics card, no library: it runs on every core the
// machine has, on the same triangles, materials and patterns that the game gets.
//
//   the studio's photo mode        the car mirrors itself and the road, glass bends and tints, lamps and cabin are lit by what really reaches them
//   a judge for the drawing        what looks wrong here is wrong in the mesh or its material, not in a game's shortcuts
//   openness for the game          openness(): how much of the sky every vertex sees and from where, once per car; a game without ray tracing closes
//                                  its gaps, arches and cabin with it and keeps the sky out of reflections that the car itself blocks (vk_light_glsl.h)
//
//   vg::Tracer t; t.setCar(mesh); t.setSky(vg::roadSky()); t.begin(1600, 900, view); while (t.samples() < 200) t.pass(); t.picture(rgba);
#pragma once
#include "vehgen.h"
#include "vk_life.h"
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace vg {

struct TraceSky {      // light from all round, as a camera saw it (equirectangular, rows from above)
    int w = 0, h = 0;
    std::vector<uint8_t> px;               // RGB8, light x coded c = sqrt(x / (x + 1)); or
    std::vector<float> light;              // the same as plain numbers
    float turn = 0; bool flip = false;     // u = turn + (flip ? 1 : -1) * atan2(x, z) / 2 pi
    float eye = 1.6f, dome = 14;           // height of that camera; radius of the ground and the dome its picture is laid on
    float sun[3] = {0, 1, 0}, sunLight[3] = {};      // a sun that is not in the picture: direction, light across it
    float sunSize = 0.0060f;               // its radius (rad)
    float gain[3] = {1, 1, 1};             // white balance
    bool ground = true; float floor[3] = {-1, -1, -1};      // a floor under the car; its colour (negative: what the picture shows there)
    float floorRough = 0.55f, floorGloss = 0.5f, floorEdge = 1;      // floorEdge: how much of a mirror it is seen flat
    std::shared_ptr<const std::vector<uint8_t>> grit; int gritSize = 0; float gritMetres = 1;      // a scan laid over the floor near the car: RGB8 tone (128: as it is)
    float exposure = 1;
};
TraceSky roadSky(float turn = 0);          // the scanned road of the kit; w = 0 without one
TraceSky studioSky(float warmth = 0);      // a dark room with long soft boxes over and beside the car
bool readHDR(const uint8_t* data, size_t n, TraceSky& s, std::string* err = nullptr);      // a Radiance .hdr picture as light

struct TracePose { float doors = 0, hood = 0, trunk = 0, steer = 0, spin = 0; bool lights = false, brake = false, reverse = false, hazards = false; float lamps = 1; LifeAmount life; };      // life: dust, road film, swirls and chips (vk_life.h); all 0: as new
struct TraceView { float eye[3] = {4, 1.2f, 6}, target[3] = {0, .6f, 0}; float fov = 32, shiftX = 0, shiftY = 0; float blur = 0, focus = 0; };      // fov: vertical, degrees; blur: radius of the lens (m), focus: distance of what is sharp (0: the target)

class Tracer {
public:
    Tracer(); ~Tracer();
    void setCar(const VehicleMesh& m, const TracePose& pose = TracePose());
    void setSky(TraceSky sky);
    void begin(int w, int h, const TraceView& v);
    bool pass(const std::atomic<bool>* stop = nullptr);      // one more path for every pixel; false when stopped
    int samples() const;
    // what has come together so far, rows from above. clean: noise taken out along edges
    void picture(std::vector<uint8_t>& rgba, float exposure = 1, bool clean = true) const;
    std::vector<float> light() const;      // the same before the tone curve, RGB
    // Openness of points: 4 bytes each, how open (0..1) and the mean open direction (-1..1 coded 0..1). rays per point; hidden parts of the car (glass) let light through.
    std::vector<uint8_t> openness(const std::vector<float>& pos, const std::vector<float>& nrm, int rays = 48, float reach = 3.0f, const std::atomic<bool>* stop = nullptr) const;
    size_t triangles() const; double buildSeconds() const;
    int threads = 0;                       // 0: all there are
    int depth = 9;
private:
    struct Impl; std::unique_ptr<Impl> d;
};

// The openness of a whole car for a game or a quick renderer: 4 bytes per vertex, in the order of the mesh, in each part's own space, laid out as
// vk_light_glsl.h reads it. pose: a second set for the car with everything open; blend the two by how far it is open. Wheels are done by
// themselves, since they turn. On four cores 7 s for LOD0, 3.5 s for LOD1, 1.5 s for LOD2; once per car, or keep it in a file with the car. Half the rays take half the time.
struct CarOpenness { std::vector<std::vector<uint8_t>> parts, wheel, wheelRear; };
CarOpenness carOpenness(const VehicleMesh& m, const TracePose& pose = TracePose(), int rays = 32, int threads = 0, const std::atomic<bool>* stop = nullptr);

}  // namespace vg
