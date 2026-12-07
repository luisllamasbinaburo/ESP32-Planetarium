// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <M5Unified.h>
#include "Config.h"
#include "Orientation.h"
#include "Sky.h"

Orientation orientation;
Sky sky;
M5Canvas frame(&M5.Display);
uint32_t lastFrame = 0;
uint32_t lastImu = 0;
uint32_t renderMicros = 0;
unsigned renderedFrames = 0;
bool displayReady = false;
bool imuAvailable = false;

void setup() {
    auto config = M5.config();
    M5.begin(config);
    M5.Display.setRotation(0);
    M5.Display.setBrightness(Settings::BRIGHTNESS);
    imuAvailable = M5.Imu.isEnabled();
    frame.setColorDepth(16);
    displayReady = frame.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
    if (displayReady) sky.begin(frame.width(), frame.height());
    if (!displayReady) {
        M5.Display.fillScreen(0);
        M5.Display.setTextColor(0xffff);
        M5.Display.drawString("Not enough memory", 2, 20);
    }
    lastFrame = millis();
    lastImu = lastFrame;
}

void loop() {
    M5.update();
    if (M5.BtnA.wasPressed()) orientation.recenter();
    if (M5.BtnB.wasPressed()) sky.toggleZoom();
    const uint32_t now = millis();
    if (imuAvailable && now-lastImu >= Settings::IMU_SAMPLE_MS) {
        const float dt = (now-lastImu)*0.001f;
        lastImu = now;
        if (M5.Imu.update()) {
            const auto data = M5.Imu.getImuData();
            orientation.update({data.accel.x,data.accel.y,data.accel.z},
                               {data.gyro.x,data.gyro.y,data.gyro.z},dt);
        }
    }
    const uint32_t elapsed = now - lastFrame;
    if (!displayReady || elapsed < Settings::FRAME_MS) {
        delay(1);
        return;
    }
    lastFrame = now;
    const uint32_t start = micros();
    sky.render(frame,orientation.relative(),orientation.ready(),imuAvailable);
    frame.pushSprite(0, 0);
    if (Settings::REPORT_FRAME_TIME) {
        renderMicros += micros() - start;
        if (++renderedFrames == 60) {
            Serial.printf("render + push: %.1f ms\n", renderMicros/60000.0f);
            renderMicros = 0;
            renderedFrames = 0;
        }
    }
}
