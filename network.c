#include "network.h"
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "lwip/tcp.h"
#include "lwip/pbuf.h"
#include "lwip/ip_addr.h"
#include "hardware/watchdog.h"
#include <stdio.h>
#include <string.h>

// WiFi credentials - REPLACE THESE
#define WIFI_SSID "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"

// Connection state
typedef struct {
    struct tcp_pcb *pcb;
    bool complete;
} http_state_t;

// Globals used for callbacks
// Note: In a production system, these should be passed in the arg structure
static float g_value;
static char g_title[128];

void breath_led(void)
{
    // Turn LED on
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
    sleep_ms(2); 
    
    // Turn LED off
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
	
    watchdog_update();
}

// Callback when data is received
static err_t recv_callback(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    http_state_t *state = (http_state_t*)arg;
    
    if (!p) {
        tcp_close(pcb);
        state->complete = true;
        return ERR_OK;
    }
    
    // Print received data
    printf("Response:\n%.*s\n", p->len, (char*)p->payload);
    
    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    
    return ERR_OK;
}

// Callback when connection is established
static err_t connected_callback(void *arg, struct tcp_pcb *pcb, err_t err) {
    // http_state_t *state = (http_state_t*)arg;
    
    if (err != ERR_OK) {
        printf("Connection failed\n");
        return err;
    }
    
    printf("Connected! Sending POST request...\n");
		
    // Prepare POST data
    char json_data[256];
    snprintf(json_data, sizeof(json_data), "{\"%s\":%f}", g_title, g_value);
    
    // Build HTTP POST request
    char request[512];
    snprintf(request, sizeof(request),
        "POST / HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        SERVER_HOST, strlen(json_data), json_data);
    
    // Send the request
    err = tcp_write(pcb, request, strlen(request), TCP_WRITE_FLAG_COPY);
    if (err != ERR_OK) {
        printf("Write failed: %d\n", err);
        return err;
    }
    
    tcp_output(pcb);
    return ERR_OK;
}

// Perform HTTP POST
bool http_post(const char *server_ip, const char *title, float v) {
    breath_led();
	
    g_value = v;
    strncpy(g_title, title, sizeof(g_title) - 1);
    g_title[sizeof(g_title) - 1] = '\0';
	
    http_state_t state = {0};
    struct tcp_pcb *pcb = tcp_new();
    
    if (!pcb) {
        printf("Failed to create PCB\n");
        return false;
    }
    
    state.pcb = pcb;
    tcp_arg(pcb, &state);
    tcp_recv(pcb, recv_callback);
    
    // Convert IP address
    ip_addr_t addr;
    ipaddr_aton(server_ip, &addr);
    
    // Connect to server
    err_t err = tcp_connect(pcb, &addr, SERVER_PORT, connected_callback);
    if (err != ERR_OK) {
        printf("Connection failed: %d\n", err);
        tcp_close(pcb);
        return false;
    }
    
    watchdog_update();
    // Wait for completion (timeout after 10 seconds)
    int timeout = 10000;
    while (!state.complete && timeout > 0) {
        cyw43_arch_poll();
        sleep_ms(10);
        timeout -= 10;
        watchdog_update();
    }
    breath_led();
    return state.complete;
}

void close_wifi(){
    cyw43_arch_deinit();
}

void setup_wifi(){
    if (cyw43_arch_init()) {
        printf("WiFi init failed\n");
    }
    
    cyw43_arch_enable_sta_mode();
    
    printf("Connecting to WiFi...\n");
    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, 
                                           CYW43_AUTH_WPA2_AES_PSK, 30000)) {
        printf("WiFi connection failed\n");
    }
    
    printf("Connected!\n");
		
    breath_led();
    sleep_ms(500);
    breath_led();
		
    watchdog_update();
		
    bool test = http_post(SERVER_IP, "TEST", 0);
    if (!test){
        close_wifi();
        setup_wifi();
        watchdog_update();
    }
}
