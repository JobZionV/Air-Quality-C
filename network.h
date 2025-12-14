#ifndef NETWORK_H
#define NETWORK_H

#include <stdbool.h>
#include "pico/cyw43_arch.h"

// Server details
#define SERVER_HOST "httpbin.org"
#define SERVER_IP "10.30.170.158"  // Replace with actual IP or use DNS
#define SERVER_PORT 3000

// Initialize WiFi
void setup_wifi(void);

// Close WiFi
void close_wifi(void);

// Perform HTTP POST
bool http_post(const char *server_ip, const char *title, float v);

// UI helper needed by network (and others)
void breath_led(void);

#endif
