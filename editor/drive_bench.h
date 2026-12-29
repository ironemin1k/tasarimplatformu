// drive_bench.h - "Sürüş" of the studio: what the car is made of and does on the road (vk_drive, vk_drivesim), and the car at work on the spot, as on a
// rolling road: its solver drives, the picture shows body, wheels, arms, springs, steering wheel, needles, pedals and wipers (vk_motion).
#pragma once
#include "renderer.h"
#include "../core/vk_drivesim.h"
#include <memory>
#include <mutex>
#include <thread>

enum DriveTest : int { DT_START, DT_BRAKE, DT_CORNER, DT_SLALOM, DT_BOUNCE, DT_HANDS, DT_COUNT };
extern const char* const kDriveTestName[DT_COUNT]; extern const char* const kDriveTestKey[DT_COUNT];      // for the menu, for the command line

class DriveBench {
public:
    ~DriveBench();
    int test = DT_START;
    void measure(std::shared_ptr<vg::Kit> kit, const vg::Spec& s);      // on a worker thread; does nothing when this car is measured or being measured
    void wait() { join(); }
    bool known() const { return ready; } bool busy() const { return working; }
    const vg::DriveSpec& spec() const { return sheet; } const vg::DriveReport& report() const { return result; }
    void start(const vg::VehicleMesh& shown);                           // needs known()
    void stop(Renderer& r); void drop() { on = false; }                 // drop: the car on screen has been replaced
    bool active() const { return on; }
    void show(Renderer& r, float seconds, RenderSettings& rs);          // every frame
    std::string line() const;                                           // speed, gear, what it feels
private:
    void join();
    std::thread th; std::mutex m; std::vector<uint8_t> of, asked; vg::DriveSpec sheet, sheetNew; vg::DriveReport result, resultNew; bool ready = false, working = false, done = false;
    bool on = false; double clock = 0, over = 0; std::unique_ptr<vg::DriveSim> car; vg::Rig rig; vg::Controls hands; float side = 0, along = 0;
};
