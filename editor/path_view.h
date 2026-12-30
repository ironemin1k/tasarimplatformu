// path_view.h - "Gerçek ışık": the picture on screen traced ray by ray (core/vk_trace) on the processor, while the camera stands still.
// The window never waits: a thread of its own adds passes and hands over a cleaner picture now and then; any change starts it again.
#pragma once
#include "../core/vk_trace.h"
#include "renderer.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

class PathView {
public:
    ~PathView() { stop(); }
    bool on = false;
    int most = 600;                         // passes after which the picture is left alone
    // every frame: what should be on screen now. stamp: changes with the car
    void want(const vg::VehicleMesh& car, uint64_t stamp, const Camera& cam, const RenderSettings& rs, int w, int h);
    bool show();                            // main thread: takes over a new picture; true while there is one to draw
    unsigned texture() const { return tex; }
    int width() const { return tw; }
    int height() const { return th; }
    int passes() const { return shown; }
    // the same view in another size, without the window (blocks): for "Fotoğraf" and the tests
    void still(const vg::VehicleMesh& car, uint64_t stamp, const Camera& cam, const RenderSettings& rs, int w, int h, int passes, std::vector<uint8_t>& rgba);
    void stop();                            // ends the thread
    void drop();                            // forgets the picture (another car is coming)
private:
    struct Job { std::shared_ptr<const vg::VehicleMesh> car; uint64_t stamp = 0; vg::TracePose pose; vg::TraceView view; int env = 0, w = 0, h = 0; float turn = 0, exposure = 1; };
    static Job jobOf(const Camera& cam, const RenderSettings& rs, int w, int h);
    static bool same(const Job& a, const Job& b);
    void place(const Job& j);               // loads car and surroundings where they changed
    void run();
    vg::Tracer tracer; uint64_t inTree = 0; vg::TracePose inPose; int inEnv = -1; float inTurn = -9;
    std::thread th_; std::mutex m, work; std::condition_variable cv; bool quit = false, fresh = false; std::atomic<bool> cut{false};
    Job goal; bool have = false; double changed = 0;
    std::vector<uint8_t> px; int pw = 0, ph = 0, pn = 0; bool ready = false;
    unsigned tex = 0; int tw = 0, th = 0, shown = 0;
};
