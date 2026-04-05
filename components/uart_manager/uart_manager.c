#include "uart_manager.h"
#include "driver/uart.h"
#include "esp_log.h"
#include <string.h>

#define UART_PORT_NUM      UART_NUM_0
#define BUF_SIZE           1024
#define TAG_UART           "UART_MGR"

void uart_manager_init(void) {
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    
    // Install driver with a buffer twice the size of our read buffer
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT_NUM, BUF_SIZE * 2, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_PORT_NUM, &uart_config));
    
    ESP_LOGI(TAG_UART, "UART Initialized");
}

void uart_manager_send_str(const char* str) {
    if (str == NULL) return;
    uart_write_bytes(UART_PORT_NUM, str, strlen(str));
}

int uart_manager_read(uint8_t* data, uint32_t max_len) {
    // Read with a very short timeout (non-blocking feel)
    int len = uart_read_bytes(UART_PORT_NUM, data, max_len, 20 / portTICK_PERIOD_MS);
    return len; // Returns -1 on error, or number of bytes
}