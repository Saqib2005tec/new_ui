#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_log.h"

// Include your custom components
#include "wifi_mesh.h"
#include "web_server.h"

#define TAG "MAIN"



// --- CALLBACK: When user clicks "Send Alert" on the Website ---
void on_web_send(char *target_node, char *target_device, char *sender_device, char *message) {
    wifi_mesh_send_device_to_device(target_node, target_device, sender_device, message);
}

void app_main(void) {
    ESP_LOGI(TAG, "Starting Disaster Management Mesh Node...");

    // 1. ROBUST NVS INITIALIZATION (Required for Wi-Fi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 2. INITIALIZE MESH (Give this board a specific name!)
    // IMPORTANT: Change this name for each physical ESP32 you flash
    // e.g., "HQ_BASE", "POLE_1", "RIVER_SENSOR"
    wifi_mesh_init("blacky_bord"); // <--- Change this name for each device!
    
    // 3. INITIALIZE WEB SERVER
    web_server_init(on_web_send);

    ESP_LOGI(TAG, "System Ready. Background Heartbeat and Web Server are running.");

    // 4. MAIN LOOP
    // We don't need the manual terminal typing logic anymore.
    // The web server and mesh tasks run autonomously in the background!
    while(1) {
        // Optional: Print the number of connected nodes every 10 seconds to the terminal
        dynamic_peer_t temp_peers[MAX_PEERS];
        int count = wifi_mesh_get_active_peers(temp_peers);
        ESP_LOGI(TAG, "Status Update: %d active peers detected on the mesh.", count);
        
        vTaskDelay(pdMS_TO_TICKS(10000)); 
    }
}