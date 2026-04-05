#include "wifi_mesh.h"
#include <string.h>
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "web_server.h"

#define TAG_MESH "MESH_NET"

static char my_node_name[20] = "UNKNOWN";
static uint8_t broadcast_addr[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

// Local Device Roster 
static char local_devices[MAX_DEVICES_PER_NODE][15];
static int local_device_count = 0;

// Dynamic Network Roster
static dynamic_peer_t active_peers[MAX_PEERS];
static int peer_count = 0;

// --- API: Register a local phone ---
void wifi_mesh_register_local_device(const char *device_name) {
    for(int i=0; i<local_device_count; i++) {
        if(strcmp(local_devices[i], device_name) == 0) return; 
    }
    if(local_device_count < MAX_DEVICES_PER_NODE) {
        strncpy(local_devices[local_device_count], device_name, 14);
        local_devices[local_device_count][14] = '\0'; // Safety NULL
        local_device_count++;
        ESP_LOGI(TAG_MESH, "Registered Local Device: %s", device_name);
    }
}

// Helper: Process Heartbeats
static void process_heartbeat(const uint8_t *mac, mesh_msg_t *msg) {
    for (int i = 0; i < peer_count; i++) {
        if (memcmp(active_peers[i].mac, mac, 6) == 0) {
            strcpy(active_peers[i].name, msg->sender_node);
            active_peers[i].device_count = msg->heartbeat_device_count;
            for(int j=0; j < msg->heartbeat_device_count; j++) {
                strcpy(active_peers[i].attached_devices[j], msg->heartbeat_devices[j]);
            }
            return;
        }
    }
    if (peer_count < MAX_PEERS) {
        memcpy(active_peers[peer_count].mac, mac, 6);
        strcpy(active_peers[peer_count].name, msg->sender_node);
        active_peers[peer_count].device_count = msg->heartbeat_device_count;
        for(int j=0; j < msg->heartbeat_device_count; j++) {
            strcpy(active_peers[peer_count].attached_devices[j], msg->heartbeat_devices[j]);
        }
        
        esp_now_peer_info_t peer_info = {0};
        memcpy(peer_info.peer_addr, mac, 6);
        esp_now_add_peer(&peer_info);
        peer_count++;
    }
}

static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    if (len == sizeof(mesh_msg_t)) {
        mesh_msg_t *msg = (mesh_msg_t *)data;

        if (msg->type == 1) {
            process_heartbeat(info->src_addr, msg);
        } else if (msg->type == 0) {
            ESP_LOGI(TAG_MESH, "RX from %s (Node %s): %s", msg->sender_device, msg->sender_node, msg->payload);
            web_server_add_to_inbox(msg->sender_device, msg->target_device, msg->payload);
        }
    }
}

static void heartbeat_task(void *pvParameter) {
    mesh_msg_t hb_msg;
    while(1) {
        memset(&hb_msg, 0, sizeof(hb_msg));
        hb_msg.type = 1; 
        strcpy(hb_msg.sender_node, my_node_name);
        
        hb_msg.heartbeat_device_count = local_device_count;
        for(int i=0; i<local_device_count; i++) {
            strcpy(hb_msg.heartbeat_devices[i], local_devices[i]);
        }

        esp_now_send(broadcast_addr, (uint8_t*)&hb_msg, sizeof(hb_msg));
        vTaskDelay(pdMS_TO_TICKS(3000)); 
    }
}

void wifi_mesh_init(const char *name) {
    strcpy(my_node_name, name);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE));

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));

    esp_now_peer_info_t peer = {0};
    memcpy(peer.peer_addr, broadcast_addr, 6);
    if (!esp_now_is_peer_exist(broadcast_addr)) esp_now_add_peer(&peer);

    xTaskCreate(heartbeat_task, "heartbeat_task", 2048, NULL, 5, NULL);
}

void wifi_mesh_send_device_to_device(char *target_node, char *target_device, char *sender_device, char *message) {
    uint8_t target_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}; 

    if (strcmp(target_node, "ALL") != 0 && strcmp(target_node, my_node_name) != 0) {
        for (int i = 0; i < peer_count; i++) {
            if (strcmp(active_peers[i].name, target_node) == 0) {
                memcpy(target_mac, active_peers[i].mac, 6);
                break;
            }
        }
    }

    mesh_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = 0; 
    strcpy(msg.sender_node, my_node_name);
    strncpy(msg.sender_device, sender_device, 14);
    strncpy(msg.target_device, target_device, 14);
    strncpy(msg.payload, message, sizeof(msg.payload) - 1);

    esp_now_send(target_mac, (uint8_t *)&msg, sizeof(msg));
}

// ---> THE DROPDOWN FIX IS HERE <---
// We now inject THIS board's local devices into the list before passing it to the Web Server!
int wifi_mesh_get_active_peers(dynamic_peer_t *peer_array_out) {
    int total_nodes = 0;
    
    // 1. Add OURSELVES first
    strcpy(peer_array_out[0].name, my_node_name);
    peer_array_out[0].device_count = local_device_count;
    for(int i=0; i<local_device_count; i++) {
        strcpy(peer_array_out[0].attached_devices[i], local_devices[i]);
    }
    total_nodes++;

    // 2. Add all remote peers
    for(int i=0; i<peer_count; i++) {
        peer_array_out[total_nodes] = active_peers[i];
        total_nodes++;
    }
    
    return total_nodes;
}