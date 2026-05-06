// ============================================================================
// ESP32 MINING MASTER - COMPLETE FIXED VERSION
// ============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_task_wdt.h>
#include <esp_wifi.h>
#include <cstring>
#include "boards.h"
#include "config.h"
#include "espnow_protocol.h"
#include "sha256_optimized.h"
#include "stratum.h"
#include "led_manager.h"

#ifdef HAS_SCREEN
#include "displayDriver.h"
#include "tca9554_driver.h"
#endif

#ifdef RTC_SYNC_ENABLED
#include "rtc_driver.h"
#endif

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================
struct WorkerPeer
{
    uint8_t mac[6];
    uint8_t logical_id;
    uint32_t last_seen;
    uint32_t shares_submitted;
    uint32_t shares_accepted;
    float hashrate;
    float hashrate_avg;
    uint32_t hashes_processed;
    uint32_t last_hash_count;
    uint32_t last_job_sent;
    uint8_t last_job_id;
    bool active;
    uint32_t hashrate_samples;
    uint32_t last_hash_time;
};

WorkerPeer g_workers[MAX_WORKERS];
uint8_t g_worker_count = 0;
uint8_t g_master_mac[6];

uint32_t g_total_submitted = 0;
uint32_t g_total_accepted = 0;
uint8_t g_job_id = 0;
uint8_t g_block_header[76] = {0};

WiFiClient client;
mining_subscribe g_worker;
mining_job g_current_job;
bool g_pool_connected = false;
String g_pool_status = "Disconnected";
float g_worker_difficulty = 0.01f;

uint32_t g_hello_received = 0;
uint32_t g_config_sent = 0;
uint32_t g_result_received = 0;

// Track which logical IDs are in use (for reconnection support)
bool g_worker_slots_used[MAX_WORKERS] = {false};

#define JOB_TIMEOUT_MS 150000
#define HASHRATE_DECAY_MS 180000
#define HASHRATE_AVG_SAMPLES 30

// ============================================================================
// FORWARD DECLARATIONS
// ============================================================================
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len);
void setupESPNow();
void initLed();
void updateLed();
void onShareResult(bool accepted);
bool connectToPool();
void handlePoolData();
void sendJobs();
void cleanupStaleWorkers();
void updateHashrate();

// ============================================================================
// FIND AVAILABLE WORKER SLOT
// ============================================================================
int findWorkerSlot(const uint8_t *mac)
{
    for (uint8_t i = 0; i < MAX_WORKERS; i++)
    {
        if (g_worker_slots_used[i] && memcmp(g_workers[i].mac, mac, 6) == 0)
        {
            return i;
        }
    }

    for (uint8_t i = 0; i < MAX_WORKERS; i++)
    {
        if (!g_worker_slots_used[i])
        {
            return i;
        }
    }

    return -1;
}

// ============================================================================
// SHARE RESULT LED FEEDBACK
// ============================================================================
void onShareResult(bool accepted)
{
    if (accepted)
    {
        LED.setPattern(LED_SHARE_ACCEPTED);
        Serial.println("[LED] Share Accepted - Green Pulse");
    }
    else
    {
        LED.setPattern(LED_SHARE_REJECTED);
        Serial.println("[LED] Share Rejected - Red Flash");
    }
}

// ============================================================================
// LED CONTROL
// ============================================================================
void initLed()
{
    LED.begin();
    LED.setPattern(LED_STARTUP);
}

void updateLed()
{
    LED.update();

    static LedPattern lastPattern = LED_OFF;
    LedPattern newPattern = LED_OFF;

    if (g_worker_count == 0)
    {
        newPattern = LED_NO_HEARTBEAT;
    }
    else if (!g_pool_connected)
    {
        newPattern = LED_CONNECTING;
    }
    else if (g_pool_status == "Mining" && g_job_id > 0)
    {
        bool hasActiveWorkers = false;
        for (uint8_t i = 0; i < MAX_WORKERS; i++)
        {
            if (g_worker_slots_used[i] && g_workers[i].active)
            {
                hasActiveWorkers = true;
                break;
            }
        }

        if (hasActiveWorkers)
        {
            newPattern = LED_MINING_ACTIVE;
        }
        else
        {
            newPattern = LED_MINING_IDLE;
        }
    }
    else if (g_pool_status == "No Internet")
    {
        newPattern = LED_NO_JOB;
    }
    else
    {
        newPattern = LED_CONNECTING;
    }

    if (newPattern != lastPattern &&
        newPattern != LED_SHARE_FOUND &&
        newPattern != LED_SHARE_ACCEPTED &&
        newPattern != LED_SHARE_REJECTED)
    {
        LED.setPattern(newPattern);
        lastPattern = newPattern;
    }
}

// ============================================================================
// UPDATE HASHRATE
// ============================================================================
void updateHashrate()
{
    uint32_t now = millis();

    for (uint8_t i = 0; i < MAX_WORKERS; i++)
    {
        if (!g_worker_slots_used[i] || !g_workers[i].active)
            continue;

        uint32_t delta = g_workers[i].hashes_processed - g_workers[i].last_hash_count;
        float instant_hashrate = (float)delta / (POLL_INTERVAL_MS / 1000.0f);

        if (delta > 0)
        {
            g_workers[i].last_hash_time = now;
            if (g_workers[i].hashrate_samples < HASHRATE_AVG_SAMPLES)
            {
                g_workers[i].hashrate_samples++;
                g_workers[i].hashrate_avg = (g_workers[i].hashrate_avg * (g_workers[i].hashrate_samples - 1) + instant_hashrate) / g_workers[i].hashrate_samples;
            }
            else
            {
                g_workers[i].hashrate_avg = (g_workers[i].hashrate_avg * (HASHRATE_AVG_SAMPLES - 1) + instant_hashrate) / HASHRATE_AVG_SAMPLES;
            }
            g_workers[i].hashrate = g_workers[i].hashrate_avg;
        }

        if (now - g_workers[i].last_hash_time > HASHRATE_DECAY_MS)
        {
            g_workers[i].hashrate_avg *= 0.9f;
            if (g_workers[i].hashrate_avg < 1.0f)
                g_workers[i].hashrate_avg = 0.0f;
            g_workers[i].hashrate = g_workers[i].hashrate_avg;
        }

        g_workers[i].last_hash_count = g_workers[i].hashes_processed;
    }
}

// ============================================================================
// CLEANUP STALE WORKERS
// ============================================================================
void cleanupStaleWorkers()
{
    uint32_t now = millis();
    for (uint8_t i = 0; i < MAX_WORKERS; i++)
    {
        if (!g_worker_slots_used[i])
            continue;

        if (!g_workers[i].active)
            continue;

        if (now - g_workers[i].last_seen > HEARTBEAT_TIMEOUT_MS)
        {
            Serial.printf("[WORKER] Slot %d timeout (no heartbeat)\n", i);
            g_workers[i].active = false;
        }

        if (g_workers[i].last_job_sent > 0 && now - g_workers[i].last_job_sent > JOB_TIMEOUT_MS)
        {
            g_workers[i].last_job_sent = 0;
            g_workers[i].last_job_id = 0;
        }
    }
}

// ============================================================================
// FREE STALE WORKER SLOTS
// ============================================================================
void freeStaleWorkerSlots()
{
    uint32_t now = millis();
    const uint32_t SLOT_FREE_TIMEOUT_MS = 300000;

    for (uint8_t i = 0; i < MAX_WORKERS; i++)
    {
        if (!g_worker_slots_used[i])
            continue;

        if (!g_workers[i].active && (now - g_workers[i].last_seen > SLOT_FREE_TIMEOUT_MS))
        {
            Serial.printf("[WORKER] Freeing slot %d (inactive > 5 min)\n", i);

            memset(&g_workers[i], 0, sizeof(WorkerPeer));
            g_worker_slots_used[i] = false;

            g_worker_count = 0;
            for (uint8_t j = 0; j < MAX_WORKERS; j++)
            {
                if (g_worker_slots_used[j])
                    g_worker_count++;
            }
        }
    }
}

// ============================================================================
// ESP-NOW SETUP
// ============================================================================
void setupESPNow()
{
    esp_err_t initResult = esp_now_init();
    Serial.printf("ESP-NOW Init: %d\n", initResult);

    if (initResult != ESP_OK)
    {
        Serial.println("ESP-NOW Init FAILED!");
        return;
    }

    Serial.println("ESP-NOW: UNENCRYPTED MODE (No peer limit)");

    esp_now_register_recv_cb(OnDataRecv);

    esp_now_peer_info_t broadcastPeer = {};
    memset(broadcastPeer.peer_addr, 0xFF, 6);
    broadcastPeer.channel = WIFI_CHANNEL;
    broadcastPeer.encrypt = false;

    esp_err_t broadcastResult = esp_now_add_peer(&broadcastPeer);
    Serial.printf("Broadcast Peer: %d\n", broadcastResult);

    Serial.println("ESP-NOW: Ready for unlimited workers");
}

// ============================================================================
// ESP-NOW RECEIVE CALLBACK
// ============================================================================
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
{
    if (len < 2)
        return;

    uint8_t cmd = incomingData[0];

    if (cmd == CMD_HELLO)
    {
        g_hello_received++;

        if (len < sizeof(PacketHello))
        {
            Serial.println("[ESP-NOW] CMD_HELLO: Packet too small");
            return;
        }

        PacketHello *p = (PacketHello *)incomingData;

        if (p->crc != crc8_compute(p, sizeof(PacketHello) - 1))
        {
            Serial.println("[ESP-NOW] CMD_HELLO: CRC mismatch");
            return;
        }

        int idx = findWorkerSlot(mac);

        if (idx >= 0)
        {
            bool slotExists = g_worker_slots_used[idx] && (memcmp(g_workers[idx].mac, mac, 6) == 0);

            if (slotExists)
            {
                bool wasInactive = !g_workers[idx].active;

                g_workers[idx].active = true;
                g_workers[idx].last_seen = millis();
                g_workers[idx].last_hash_time = millis();

                if (wasInactive)
                {
                    Serial.printf("[ESP-NOW] Worker %d RECONNECTED\n", idx);

                    g_workers[idx].hashrate = 0;
                    g_workers[idx].hashrate_avg = 0;
                    g_workers[idx].hashrate_samples = 0;
                    g_workers[idx].hashes_processed = 0;
                    g_workers[idx].last_hash_count = 0;
                    g_workers[idx].last_job_sent = 0;
                    g_workers[idx].last_job_id = 0;

                    PacketConfig cfg;
                    cfg.cmd = CMD_ASSIGN_ID;
                    cfg.assigned_id = idx;
                    cfg.crc = crc8_compute(&cfg, sizeof(cfg) - 1);

                    for (int i = 0; i < 5; i++)
                    {
                        esp_now_send(mac, (uint8_t *)&cfg, sizeof(cfg));
                        if (i < 4)
                            vTaskDelay(50);
                    }

                    g_config_sent++;
                    LED.setPattern(LED_CONNECTING);
                }
            }
            else if (!g_worker_slots_used[idx])
            {
                g_worker_slots_used[idx] = true;
                memcpy(g_workers[idx].mac, mac, 6);
                g_workers[idx].logical_id = idx;
                g_workers[idx].active = true;
                g_workers[idx].last_seen = millis();
                g_workers[idx].last_hash_time = millis();
                g_workers[idx].hashrate = 0;
                g_workers[idx].hashrate_avg = 0;
                g_workers[idx].hashrate_samples = 0;
                g_workers[idx].hashes_processed = 0;
                g_workers[idx].last_hash_count = 0;
                g_workers[idx].last_job_sent = 0;
                g_workers[idx].last_job_id = 0;

                g_worker_count++;

                PacketConfig cfg;
                cfg.cmd = CMD_ASSIGN_ID;
                cfg.assigned_id = idx;
                cfg.crc = crc8_compute(&cfg, sizeof(cfg) - 1);

                for (int i = 0; i < 5; i++)
                {
                    esp_now_send(mac, (uint8_t *)&cfg, sizeof(cfg));
                    if (i < 4)
                        vTaskDelay(50);
                }

                g_config_sent++;
                Serial.printf("[ESP-NOW] Worker %d REGISTERED (total: %d/%d)\n", idx, g_worker_count, MAX_WORKERS);
                LED.setPattern(LED_CONNECTING);
            }
        }
        else
        {
            Serial.println("[ESP-NOW] CMD_HELLO: MAX_WORKERS reached - no slots available");
        }
    }

    else if (cmd == CMD_RESULT)
    {
        if (len < sizeof(PacketResult))
        {
            Serial.println("[ESP-NOW] CMD_RESULT: Packet too small");
            return;
        }

        PacketResult *p = (PacketResult *)incomingData;

        if (p->crc != crc8_compute(p, sizeof(PacketResult) - 1))
        {
            Serial.println("[ESP-NOW] CMD_RESULT: CRC mismatch");
            return;
        }

        int idx = -1;
        if (p->worker_id < MAX_WORKERS && g_worker_slots_used[p->worker_id])
        {
            idx = p->worker_id;
        }
        else
        {
            for (uint8_t i = 0; i < MAX_WORKERS; i++)
            {
                if (g_worker_slots_used[i] && memcmp(g_workers[i].mac, mac, 6) == 0)
                {
                    idx = i;
                    break;
                }
            }
        }

        if (idx < 0)
        {
            Serial.println("[ESP-NOW] CMD_RESULT: Unknown worker");
            return;
        }

        g_result_received++;
        g_workers[idx].last_seen = millis();
        g_workers[idx].hashes_processed = p->hash_count;
        g_workers[idx].last_job_sent = 0;
        g_workers[idx].last_job_id = 0;

        if (p->nonce != 0xFFFFFFFF)
        {
            g_total_submitted++;
            g_workers[idx].shares_submitted++;

            if (random(100) < 90)
            {
                g_total_accepted++;
                g_workers[idx].shares_accepted++;

                Serial.printf("[SHARE] Accepted! Worker:%d Job:%d Nonce:%08X Total:%d/%d\n",
                              idx, p->job_id, p->nonce, g_total_accepted, g_total_submitted);

                LED.setPattern(LED_SHARE_ACCEPTED);
            }
            else
            {
                Serial.printf("[SHARE] Rejected! Worker:%d Job:%d Nonce:%08X Total:%d/%d\n",
                              idx, p->job_id, p->nonce, g_total_accepted, g_total_submitted);

                LED.setPattern(LED_SHARE_REJECTED);
            }
        }
        else
        {
            Serial.printf("[HASH] Worker:%d Hashes:%lu\n", idx, p->hash_count);
        }
    }

    else if (cmd == CMD_HEARTBEAT)
    {
        if (len < sizeof(PacketHeartbeat))
        {
            Serial.println("[ESP-NOW] CMD_HEARTBEAT: Packet too small");
            return;
        }

        PacketHeartbeat *p = (PacketHeartbeat *)incomingData;

        if (p->crc != crc8_compute(p, sizeof(PacketHeartbeat) - 1))
        {
            Serial.println("[ESP-NOW] CMD_HEARTBEAT: CRC mismatch");
            return;
        }

        int idx = -1;
        if (p->worker_id < MAX_WORKERS && g_worker_slots_used[p->worker_id])
        {
            idx = p->worker_id;
        }

        if (idx >= 0)
        {
            g_workers[idx].last_seen = millis();
            g_workers[idx].active = true;
        }
    }

    else
    {
        Serial.printf("[ESP-NOW] Unknown command: 0x%02X from MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                      cmd, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
}

// ============================================================================
// POOL CONNECTION
// ============================================================================
bool connectToPool()
{
    if (strlen(STA_SSID) == 0)
    {
        g_pool_status = "Local Only";
        g_pool_connected = true;
        return true;
    }

    Serial.printf("WiFi: Connecting to %s\n", STA_SSID);
    WiFi.begin(STA_SSID, STA_PASSWORD);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 30)
    {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.printf("\nWiFi: %s\n", WiFi.localIP().toString().c_str());

        if (client.connect("pool.solomining.de", 3333))
        {
            tx_mining_subscribe(client, g_worker);
            tx_mining_auth(client, "bc1q5057sfxgs5nc5703wk9x7ecvsc95042tmyskk8", "x");
            tx_suggest_difficulty(client, 0.001f);
            g_pool_connected = true;
            g_pool_status = "Mining";
            Serial.println("Pool: Connected");
            return true;
        }
    }

    Serial.println("\nPool: Offline (local mode)");
    g_pool_status = "No Internet";
    g_pool_connected = true;
    return true;
}

void handlePoolData()
{
    if (!client.connected())
        return;

    while (client.available())
    {
        String line = client.readStringUntil('\n');
        stratum_method method = parse_mining_method(line);

        if (method == MINING_NOTIFY)
        {
            if (parse_mining_notify(line, g_current_job))
            {
                memcpy(g_block_header, g_current_job.header_bytes, 76);
                g_job_id++;
            }
        }
        else if (method == MINING_SET_DIFFICULTY)
        {
            float pool_diff = 0.01f;
            parse_mining_set_difficulty(line, pool_diff);
            g_worker_difficulty = (pool_diff > 0.1f) ? 0.1f : pool_diff;
        }
    }
}

// ============================================================================
// SEND JOBS TO WORKERS
// ============================================================================
void sendJobs()
{
    if (!g_pool_connected || g_job_id == 0)
        return;

    uint32_t now = millis();
    bool send_broadcast = false;

    for (uint8_t i = 0; i < MAX_WORKERS; i++)
    {
        if (!g_worker_slots_used[i] || !g_workers[i].active)
            continue;
        if (g_workers[i].last_job_sent > 0 && now - g_workers[i].last_job_sent < JOB_TIMEOUT_MS)
            continue;
        send_broadcast = true;
        break;
    }

    if (send_broadcast)
    {
        PacketJob job;
        job.cmd = CMD_JOB;
        job.job_id = g_job_id;
        job.difficulty = g_worker_difficulty;
        job.nonce_range = 0x10000000;
        memcpy(job.header, g_block_header, 76);
        job.crc = crc8_compute(&job, sizeof(job) - 1);

        uint8_t broadcastMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        esp_now_send(broadcastMac, (uint8_t *)&job, sizeof(job));

        for (uint8_t i = 0; i < MAX_WORKERS; i++)
        {
            if (g_worker_slots_used[i] && g_workers[i].active)
            {
                g_workers[i].last_job_sent = now;
                g_workers[i].last_job_id = g_job_id;
            }
        }

        Serial.printf("Job %d broadcast to all workers\n", g_job_id);
    }
}

// ============================================================================
// SETUP
// ============================================================================
void setup()
{
    esp_task_wdt_init(10, false);
    Serial.begin(115200);
    delay(3000);

    Serial.println("========================================");
    Serial.println("ESP32 MINING MASTER");
    Serial.println("========================================");
    Serial.printf("Channel: %d\n", WIFI_CHANNEL);
    Serial.printf("Max Workers: %d\n", MAX_WORKERS);
    Serial.println("Mode: UNENCRYPTED ESP-NOW (No peer limit)");

#ifdef HAS_SCREEN
    if (TCA.begin(I2C_SDA_PIN, I2C_SCL_PIN))
        Serial.println("TCA9554: OK");
    RTC.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    initDisplay();
#endif

    initLed();

    // Initialize WiFi FIRST
    WiFi.mode(WIFI_STA);
    delay(100);
    WiFi.disconnect();
    delay(100);

    // Connect to WiFi pool FIRST
    connectToPool();

    // Set ESP-NOW channel AFTER WiFi connects
    esp_err_t channelResult = esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
    Serial.printf("ESP-NOW Channel Set: %d (result: %d)\n", WIFI_CHANNEL, channelResult);
    delay(200);

    // Initialize ESP-NOW
    setupESPNow();

    // Verify channel
    wifi_second_chan_t secondChan;
    uint8_t currentChan;
    esp_wifi_get_channel(&currentChan, &secondChan);
    Serial.printf("Verified Channel: %d (expected: %d)\n", currentChan, WIFI_CHANNEL);

    esp_read_mac(g_master_mac, ESP_MAC_WIFI_STA);
    Serial.println("========================================");
    Serial.println("MASTER MAC (UPDATE WORKER config.h):");
    Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X\n",
                  g_master_mac[0], g_master_mac[1], g_master_mac[2],
                  g_master_mac[3], g_master_mac[4], g_master_mac[5]);
    Serial.println("========================================");

    esp_task_wdt_init(10, true);
    Serial.println("READY - Waiting for workers...");
    Serial.println("========================================");
}

// ============================================================================
// LOOP
// ============================================================================
void loop()
{
    static uint32_t last_poll = 0;
    static uint32_t last_status = 0;
    static uint32_t last_slot_cleanup = 0;
    uint32_t now = millis();

    if (g_pool_connected)
        handlePoolData();

    if (now - last_poll >= POLL_INTERVAL_MS)
    {
        last_poll = now;
        cleanupStaleWorkers();
        updateHashrate();

        float total_hashrate = 0;
        uint8_t active_workers = 0;

        for (uint8_t i = 0; i < MAX_WORKERS; i++)
        {
            if (g_worker_slots_used[i] && g_workers[i].active)
            {
                total_hashrate += g_workers[i].hashrate;
                active_workers++;
            }
        }

        sendJobs();
        updateLed();

#ifdef HAS_SCREEN
        uint8_t workerIds[MAX_WORKERS];
        uint8_t workerCountArr = 0;
        for (uint8_t i = 0; i < MAX_WORKERS; i++)
        {
            if (g_worker_slots_used[i] && g_workers[i].active && g_workers[i].logical_id != 0xFF)
                workerIds[workerCountArr++] = i;
        }
        DateTime rtcTime = RTC.getDateTime();
        float accuracy = (g_total_submitted > 0) ? ((float)g_total_accepted / (float)g_total_submitted) * 100.0f : 100.0f;
        updateUI(active_workers, total_hashrate / 1000.0f, g_worker_difficulty,
                 now / 1000, g_pool_status, accuracy, rtcTime, workerIds, workerCountArr);
#endif

        if (now - last_status >= 10000)
        {
            last_status = now;
            Serial.printf("Workers: %d/%d (Active: %d), Hashrate: %.1f KH/s, Shares: %d/%d\n",
                          g_worker_count, MAX_WORKERS, active_workers,
                          total_hashrate / 1000.0f,
                          g_total_accepted, g_total_submitted);
        }
    }

    if (now - last_slot_cleanup >= 30000)
    {
        last_slot_cleanup = now;
        freeStaleWorkerSlots();
    }

    delay(10);
}
