#ifndef DISPLAY_DRIVER_H
#define DISPLAY_DRIVER_H

#ifdef HAS_SCREEN
#include <stdint.h>
#include <WiFi.h>
#include <vector>
#include "tca9554_driver.h"
#include "rtc_driver.h"
#include "sd_logger.h"

struct WorkerData
{
    uint8_t id;
    uint8_t mac[6];
    uint32_t last_seen;
    float hashrate;
    uint32_t shares_submitted;
    uint32_t shares_accepted;
    bool active;
};

void initDisplay();
void setBacklight(uint8_t brightness);
void updateUI(int workerCount, float totalHashrate, float diff,
              uint32_t uptime, String status, float acc,
              DateTime &rtcTime, const uint8_t *workerIds, uint8_t workerCountArr);
void drawWorkerBoxes(const std::vector<WorkerData> &workers);
void drawDebugInfo(const String &logMessage);
void drawHashrateBox(float totalHashrate);

#endif // HAS_SCREEN
#endif // DISPLAY_DRIVER_H
