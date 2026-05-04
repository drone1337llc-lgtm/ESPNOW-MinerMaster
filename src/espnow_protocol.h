#ifndef ESPNOW_PROTOCOL_H
#define ESPNOW_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

#pragma pack(push, 1)

// Registration Packet (Worker -> Master)
struct PacketHello
{
    uint8_t cmd;          // CMD_HELLO
    uint8_t mac[6];       // Worker MAC
    uint8_t requested_id; // Worker's desired ID
    uint8_t crc;
};

// Config Packet (Master -> Worker)
struct PacketConfig
{
    uint8_t cmd;         // CMD_ASSIGN_ID
    uint8_t assigned_id; // New Logical ID (0-9)
    uint8_t crc;
};

// Job Packet (Master -> Worker)
struct PacketJob
{
    uint8_t cmd;       // CMD_JOB
    uint8_t worker_id; // Logical ID
    uint8_t job_id;
    float difficulty;
    uint32_t nonce_start;
    uint32_t nonce_range;
    uint8_t header[76]; // Block Header
    uint8_t crc;
};

// Result Packet (Worker -> Master)
struct PacketResult
{
    uint8_t cmd; // CMD_RESULT
    uint8_t worker_id;
    uint8_t job_id;
    uint32_t nonce;
    uint32_t hash_count;
    uint8_t crc;
};

// Heartbeat (Bidirectional)
struct PacketHeartbeat
{
    uint8_t cmd;
    uint8_t worker_id;
    uint8_t crc;
};

#pragma pack(pop)

#define SIZE_HELLO sizeof(PacketHello)
#define SIZE_CONFIG sizeof(PacketConfig)
#define SIZE_JOB sizeof(PacketJob)
#define SIZE_RESULT sizeof(PacketResult)
#define SIZE_HB sizeof(PacketHeartbeat)

// Declare crc8_compute (defined in sha256_optimized.cpp)
uint8_t crc8_compute(const void *data, size_t len);

#endif
