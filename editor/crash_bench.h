// crash_bench.h - "Çarpma denemesi" of the studio: the car on screen is driven into something on a worker thread, the way a game would do it:
// a rough bend first, the finished one when it is ready.
#pragma once
#include "renderer.h"
#include "wreck_play.h"
#include <mutex>
#include <string>
#include <thread>

class CrashBench {
public:
    ~CrashBench();
    int kind = CT_FRONT; float kmh = 50; bool add = true;      // add: on top of the damage it has
    void hit(std::shared_ptr<vg::Kit> kit, const vg::Spec& s, const vg::VehicleMesh& shown, int lod);
    void show(Renderer& r, float seconds);                     // every frame: takes what is ready to the screen, lets the pieces fall
    void finish(Renderer& r);                                  // waits for the result and lets everything come to rest (pictures, self test)
    void clear();                                              // the car is new again; the caller uploads its own mesh
    bool busy() const { return working; }
    bool active() const { return on; }                         // a wreck is on screen
    const std::vector<std::string>& report() const { return lines; }
private:
    void run(std::shared_ptr<vg::Kit> kit, vg::Spec s, std::shared_ptr<const vg::VehicleMesh> mesh, int lod, int test, float speed);
    void join();
    std::thread th; std::mutex m; std::shared_ptr<const vg::CrashModel> model; std::vector<uint8_t> modelOf; vg::CrashCar car;
    vg::CrashMesh ready; std::vector<vg::CrashEvent> events; vg::Impact last; std::vector<std::string> readyLines, lines; int stage = 0, taken = 0;      // 1 rough, 2 finished
    bool working = false, on = false, falling = false; WreckPlay play;
};
std::string crashPieceName(const std::string& part);           // "Bumper_F" -> "ön tampon"
