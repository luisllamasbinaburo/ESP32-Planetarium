// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-only
#include "Arduino.h"
#include "M5Unified.h"
#include "../../Planetarium/Planetarium.ino"
#include "Export.h"
#include <filesystem>
#include <stdexcept>
#include <limits>
#include <chrono>

using namespace SkyMath;

static void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
static void Tick(uint32_t ms = 40) {
    for (uint32_t t = 0; t < ms; t += 10) { SimAdvance(10); loop(); }
}
static void Reset() {
    orientation = Orientation(); sky = Sky();
    M5.BtnA = {}; M5.BtnB = {}; M5.Imu = {};
    g_simMillis = 0;
    setup();
}
static void Calibrate(Orientation& tracker) {
    for (unsigned i = 0; i < Settings::CALIBRATION_SAMPLES; ++i)
        tracker.update({0,0,1},{0,0,0},0.01f);
    Require(tracker.ready(),"Stationary calibration failed");
}
static void CheckNavigation() {
    const Vec3 mounted = Orientation::mounted({1,2,3});
    Require(mounted.x == 1 && mounted.y == -2 && mounted.z == -3,
            "180-degree X sensor mount is incorrect");
    Orientation tracker;
    Calibrate(tracker);
    // A flat face-up device can pan without being lifted toward the ceiling.
    for (int i = 0; i < 100; ++i) tracker.update({0,0,1},{0,0,30},0.01f);
    const Vec3 turned = tracker.relative().rotate({1,0,0});
    Require(turned.y < -0.48f && turned.y > -0.52f,"Inverted gyro direction or angular scale is incorrect");
    tracker.recenter();
    Require((tracker.relative().rotate({0,0,-1})-Vec3{0,0,-1}).length()<0.0001f,
            "Recentering did not restore the home camera");
    const Quaternion beforeInvalid = tracker.relative();
    tracker.update({0,0,1},{0,0,90},2);
    tracker.update({0,0,1},{0,std::numeric_limits<float>::quiet_NaN(),0},0.01f);
    Require(std::fabs(tracker.relative().w-beforeInvalid.w)<0.0001f,
            "Invalid or delayed IMU sample changed orientation");

    Orientation tilted;
    Calibrate(tilted);
    for (int i = 1; i <= 100; ++i) {
        const float angle = 30*DEG*i/100;
        tilted.update({-std::sin(angle),0,std::cos(angle)},{0,30,0},0.01f);
    }
    Require(tilted.relative().rotate({0,0,-1}).x>0.48f,"Tilt fusion did not follow physical movement");

    float x,y;
    Require(Sky::project({0,0,-1},230,67,120,x,y) && std::fabs(x)+std::fabs(y)<0.001f,
            "Sky center projection is incorrect");
    Require(!Sky::project({0,0,1},230,67,120,x,y),"Back hemisphere leaked into the view");
    const float u=60.0f/230, v=-105.0f/230, d=1+u*u+v*v;
    Require(Sky::project({2*u/d,2*v/d,-(1-u*u-v*v)/d},230,67,120,x,y) &&
            std::fabs(x-60)<0.001f && std::fabs(y-105)<0.001f,
            "Rectangular screen corner was clipped to a circle");
    Require(Sky::project({0.4f,0,-1},230,67,120,x,y) &&
            !Sky::project({0.4f,0,-1},400,67,120,x,y),"Zoom clipping failed");

    Reset();
    for (int i = 0; i < 25; ++i) Tick();
    Require(displayReady && orientation.ready(),"Sketch did not initialize and calibrate");
    const auto still = M5.Display.px;
    Tick(400);
    Require(still == M5.Display.px,"Stationary sky moved autonomously");
    M5.Imu.gz = 30;
    Tick(400);
    Require(still != M5.Display.px,"Gyroscope did not move the rendered sky");
    M5.Imu.gz = 0;
    M5.BtnA.pending = true;
    Tick();
    Require(std::fabs(orientation.relative().w)>0.999f,"A did not recenter");
    M5.BtnA.pending = false;
    M5.BtnB.pending = true;
    Tick();
    Require(sky.detail(),"B did not zoom");
    Tick();
    Require(sky.detail(),"Held B toggled repeatedly");
    M5.BtnB.pending = false;
    Tick();
    g_simMillis = std::numeric_limits<uint32_t>::max()-15;
    lastFrame = lastImu = g_simMillis;
    M5.Imu.gz = 30;
    Tick();
    Require(std::fabs(orientation.relative().z)>0.001f,"Clock rollover stopped IMU updates");
    M5.Imu.available = false;
    setup();
    Tick();
    Require(!imuAvailable,"Missing IMU was not detected");
    puts("Passed: inverted mounting, gyro direction, tilt fusion, recentering, stillness, projection, zoom, buttons, rollover and missing IMU.");
}

static void ApplyMotion(Quaternion& physical, Vec3 gyro, float seconds) {
    const Vec3 omega = gyro*DEG;
    const Quaternion d = physical*Quaternion{0,omega.x,omega.y,omega.z};
    physical = Quaternion{physical.w+d.w*seconds/2,physical.x+d.x*seconds/2,
                          physical.y+d.y*seconds/2,physical.z+d.z*seconds/2}.unit();
    const Vec3 gravity = physical.conjugate().rotate({0,0,1});
    M5.Imu.ax=gravity.x; M5.Imu.ay=gravity.y; M5.Imu.az=gravity.z;
    M5.Imu.gx=gyro.x; M5.Imu.gy=gyro.y; M5.Imu.gz=gyro.z;
}

int main(int argc, char** argv) {
    try {
        CheckNavigation();
        if (argc>1 && std::string(argv[1])=="--check") return 0;
        if (argc>1 && std::string(argv[1])=="--bench") {
            // PC render time only: useful to compare renderer changes, not ESP32 speed.
            Reset();
            for (int i=0;i<25;++i) Tick();
            const auto start=std::chrono::steady_clock::now();
            const int count=600;
            for (int i=0;i<count;++i) {
                const float angle=i*0.01f;
                sky.render(frame,{std::cos(angle/2),0.3f*std::sin(angle/2),std::sin(angle/2),0},true,true);
            }
            const std::chrono::duration<double,std::micro> elapsed=std::chrono::steady_clock::now()-start;
            printf("Average render time on this PC: %.1f us\n",elapsed.count()/count);
            return 0;
        }
        const std::string output=argc>1 ? argv[1] : "docs/images";
        std::filesystem::create_directories(output);
        Reset();
        for (int i=0;i<25;++i) Tick();
        WritePng(output+"/sky.png",ComposeFrame(),IMG_W,IMG_H);
        std::vector<std::vector<uint32_t>> frames;
        Quaternion physical;
        for (int i=0;i<200;++i) {
            Vec3 gyro{};
            if (i>=25 && i<95) gyro={0,22,6};
            if (i>=95 && i<165) gyro={0,-22,-6};
            for (int sub=0;sub<4;++sub) {
                ApplyMotion(physical,gyro,0.01f);
                Tick(10);
            }
            if (i % 2 == 0) frames.push_back(ComposeFrame());   // 12.5 fps keeps the GIF small
        }
        Require(frames.front()!=frames[45],"IMU demo did not change the view");
        Require(WriteGif(output+"/demo.gif",frames,8),"GIF export failed (is ImageMagick installed?)");
        M5.BtnA.pending=true; Tick(); M5.BtnA.pending=false;
        M5.BtnB.pending=true; Tick();
        WritePng(output+"/detail.png",ComposeFrame(),IMG_W,IMG_H);
        for (const char* name : {"demo.gif","sky.png","detail.png"})
            Require(std::filesystem::file_size(std::filesystem::path(output)/name)>0,"Missing image export");
        return 0;
    } catch (const std::exception& error) {
        fprintf(stderr,"%s\n",error.what()); return 1;
    }
}
