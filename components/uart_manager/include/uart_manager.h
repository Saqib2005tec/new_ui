#ifndef UART_MANAGER_H
#define UART_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

// Initialize UART connection
void uart_manager_init(void);

// Send a string to the serial monitor
void uart_manager_send_str(const char* str);

// Read user input (Non-blocking). Returns number of bytes read.
// data: buffer to store input
// max_len: size of buffer
int uart_manager_read(uint8_t* data, uint32_t max_len);

#endif