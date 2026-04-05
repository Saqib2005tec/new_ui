#include "web_server.h"
#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "wifi_mesh.h"

#define TAG "WEB_SERVER"
#define AP_SSID "blacky_bord"
#define AP_PASS "12345678"

#define MAX_INBOX_LEN 3000
static char inbox_buffer[MAX_INBOX_LEN] = "";
static web_send_cb_t global_send_cb = NULL;

const char *html_template = 
"<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1'>"
"<style>"
"body { font-family: sans-serif; background: #f4f4f9; padding: 20px; }"
".box { background: white; padding: 20px; border-radius: 8px; box-shadow: 0 2px 5px rgba(0,0,0,0.1); }"
"input, select { width: 100%; padding: 10px; margin-bottom: 10px; }"
"button { width: 100%; padding: 10px; background: #007bff; color: white; border: none; border-radius: 4px; }"
".msgs { background: #e9ecef; padding: 10px; border-radius: 4px; margin-top: 10px; height: 300px; overflow-y: scroll; }"
"</style></head><body>"
"<h2>⛑️ Rescue Mesh</h2>"
"<div class='box'>"
"<h4>Send Message <span id='nameDisp' style='float:right; font-size:12px; color:gray;'></span></h4>"
"<form action='/send' method='POST'>"
"<input type='hidden' id='sender' name='sender' value=''>"
"Target: <select name='target'>%s</select>" 
"Message: <input type='text' name='msg' placeholder='Type alert...' required>"
"<button type='submit'>Send</button>"
"</form></div><br><div class='box'>"
"<h4>Inbox <button onclick='location.reload()' style='width:auto; float:right; font-size:12px;'>Refresh</button></h4>"
"<div class='msgs'>%s</div>" 
"</div>"
"<script>"
"  let myName = localStorage.getItem('meshName');"
"  if (!myName) {"
"    myName = prompt('Enter your Rescue Name:');"
"    if(myName) { myName = myName.replace(/\\s+/g, '_'); localStorage.setItem('meshName', myName); }"
"  }"
"  document.getElementById('sender').value = myName;"
"  document.getElementById('nameDisp').innerText = 'Logged in as: ' + myName;"
"  "
"  document.querySelectorAll('.msg-item').forEach(m => {"
"    let tgt = m.getAttribute('data-target');"
"    let snd = m.getAttribute('data-sender');"
"    if (tgt !== 'ALL' && tgt !== myName && snd !== myName) { m.style.display = 'none'; }"
"  });"
"</script></body></html>";

static esp_err_t root_get_handler(httpd_req_t *req) {
    dynamic_peer_t peers[MAX_PEERS + 1];
    int count = wifi_mesh_get_active_peers(peers);

    char options_buf[1500] = "<option value='ALL,ALL'>🚨 Broadcast to ALL</option>";
    for (int i = 0; i < count; i++) {
        if(peers[i].device_count > 0) {
            char optgroup[60];
            snprintf(optgroup, sizeof(optgroup), "<optgroup label='%s'>", peers[i].name);
            strcat(options_buf, optgroup);
            for(int j=0; j < peers[i].device_count; j++) {
                char single_option[100];
                snprintf(single_option, sizeof(single_option), "<option value='%s,%s'>%s</option>", 
                         peers[i].name, peers[i].attached_devices[j], peers[i].attached_devices[j]);
                strcat(options_buf, single_option);
            }
            strcat(options_buf, "</optgroup>");
        }
    }

    // Increased memory buffer to prevent UI crashes!
    char *resp_buf = malloc(8192); 
    if(resp_buf) {
        snprintf(resp_buf, 8192, html_template, options_buf, inbox_buffer);
        httpd_resp_send(req, resp_buf, HTTPD_RESP_USE_STRLEN);
        free(resp_buf);
    } else {
        httpd_resp_send_500(req);
    }
    return ESP_OK;
}

void web_server_add_to_inbox(char *sender, char *target, char *message) {
    char temp_buf[MAX_INBOX_LEN + 256]; 
    snprintf(temp_buf, sizeof(temp_buf), 
             "<div class='msg-item' data-target='%s' data-sender='%s' style='border-bottom:1px solid #ccc; padding:5px;'>"
             "<b>%s:</b> %s</div>%s", 
             target, sender, sender, message, inbox_buffer);
    
    strncpy(inbox_buffer, temp_buf, MAX_INBOX_LEN - 1);
    inbox_buffer[MAX_INBOX_LEN - 1] = '\0';
}

static esp_err_t send_post_handler(httpd_req_t *req) {
    char content[256];
    // ---> THE CRASH FIX IS HERE: sizeof(content) - 1 <---
    int ret = httpd_req_recv(req, content, sizeof(content) - 1);
    if (ret <= 0) return ESP_FAIL;
    content[ret] = '\0'; 

    char msg[60] = {0}, sender[20] = {0}, target_node[20] = "ALL", target_dev[20] = "ALL";
    
    char *p_sender = strstr(content, "sender=");
    if (p_sender) {
        char *end = strchr(p_sender + 7, '&');
        if (end) { strncpy(sender, p_sender + 7, end - (p_sender + 7)); sender[end - (p_sender + 7)] = '\0'; }
        else strcpy(sender, p_sender + 7);
    }

    if(strlen(sender) > 0) wifi_mesh_register_local_device(sender);

    char *p_target = strstr(content, "target=");
    if (p_target) {
        char target_full[50] = {0};
        char *end = strchr(p_target + 7, '&');
        if (end) { strncpy(target_full, p_target + 7, end - (p_target + 7)); target_full[end - (p_target + 7)] = '\0'; }
        else strcpy(target_full, p_target + 7);
        
        char *comma = strstr(target_full, "%2C");
        if(comma) {
            strncpy(target_node, target_full, comma - target_full); target_node[comma - target_full] = '\0';
            strcpy(target_dev, comma + 3);
        } else {
            comma = strchr(target_full, ',');
            if (comma) {
                strncpy(target_node, target_full, comma - target_full); target_node[comma - target_full] = '\0';
                strcpy(target_dev, comma + 1);
            }
        }
    }

    char *p_msg = strstr(content, "msg=");
    if (p_msg) {
        char *end = strchr(p_msg + 4, '&');
        int len = end ? (end - (p_msg + 4)) : strlen(p_msg + 4);
        if(len > sizeof(msg)-1) len = sizeof(msg)-1;
        strncpy(msg, p_msg + 4, len);
        msg[len] = '\0';
        for(int i=0; i<strlen(msg); i++) if(msg[i] == '+') msg[i] = ' ';
    }

    if (global_send_cb) {
        global_send_cb(target_node, target_dev, sender, msg);
        web_server_add_to_inbox(sender, target_dev, msg);
    }

    // Safer Web Redirect
    httpd_resp_set_status(req, "303 See Other");
    httpd_resp_set_hdr(req, "Location", "/");
    httpd_resp_sendstr(req, ""); 
    return ESP_OK;
}

void web_server_init(web_send_cb_t send_callback) {
    global_send_cb = send_callback;
    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta();

    wifi_config_t ap_config = {
        .ap = { .ssid = AP_SSID, .ssid_len = strlen(AP_SSID), .password = AP_PASS, .max_connection = 4, .authmode = WIFI_AUTH_WPA_WPA2_PSK, .channel = 1 }
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA)); 
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192; // Give the web server extra memory so it doesn't crash on large forms
    httpd_handle_t server = NULL;
    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t uri_get = { .uri = "/", .method = HTTP_GET, .handler = root_get_handler, .user_ctx = NULL };
        httpd_register_uri_handler(server, &uri_get);
        httpd_uri_t uri_post = { .uri = "/send", .method = HTTP_POST, .handler = send_post_handler, .user_ctx = NULL };
        httpd_register_uri_handler(server, &uri_post);
    }
}