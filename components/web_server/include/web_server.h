#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <esp_err.h>

// Type definition for the "Send Message" callback
// This function pointer allows the web server to trigger a mesh send
typedef void (*web_send_cb_t)(char *target_node, char *target_device, char *sender_device, char *message);

// Init function: Starts the AP and the Web Server
void web_server_init(web_send_cb_t send_callback);

// Call this when a Mesh message arrives to update the Web Interface
void web_server_add_to_inbox(char *sender, char *target, char *message);

#endif