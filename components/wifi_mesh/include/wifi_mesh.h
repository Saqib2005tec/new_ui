#ifndef WIFI_MESH_H
#define WIFI_MESH_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_PEERS 10
#define MAX_DEVICES_PER_NODE 4 // Limit to save RAM

// 1. The Dynamic Peer Structure (Now tracks attached phones!)
typedef struct {
    uint8_t mac[6];
    char name[20];
    char attached_devices[MAX_DEVICES_PER_NODE][15]; // Array of phone names
    uint8_t device_count;
} dynamic_peer_t;

// 2. The Unified Message Format
typedef struct {
    uint8_t type; // 0 = Chat Message, 1 = Heartbeat
    
    char sender_node[20];
    char sender_device[15]; // "Saqib"
    
    char target_device[15]; // "John" or "ALL"
    char payload[50];
    
    // Specifically for Heartbeats:
    char heartbeat_devices[MAX_DEVICES_PER_NODE][15];
    uint8_t heartbeat_device_count;
} mesh_msg_t;

// Initialize mesh and give this board its specific name
void wifi_mesh_init(const char *my_name);

// Send message to a specific device on a specific node
void wifi_mesh_send_device_to_device(char *target_node, char *target_device, char *sender_device, char *message);

// Register a new phone to this specific ESP32 node
void wifi_mesh_register_local_device(const char *device_name);

// Expose the active peer list to the Web Server
int wifi_mesh_get_active_peers(dynamic_peer_t *peer_array_out);

#endif