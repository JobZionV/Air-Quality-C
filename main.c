
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/stdio.h"
#include "pico/stdio_usb.h"

#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "hardware/adc.h"
#include "hardware/irq.h"
#include "hardware/watchdog.h"

#include "BMP180.h"
#include "blink.pio.h"

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "cmsis_compiler.h"

#include "lwip/pbuf.h"
#include "lwip/tcp.h"

#include "RTE_Components.h"
#include <assert.h>

#if defined(__PERF_COUNTER__) && __PERF_COUNTER__
#   include "perf_counter.h"
#else
#   define __cycleof__(...)
#endif

#if defined(RTE_Compiler_EventRecorder) && defined(RTE_Compiler_IO_STDOUT_EVR)
#   include <EventRecorder.h>
#   include "EventRecorderConf.h"
#endif

#if EVENT_TIMESTAMP_SOURCE != 1
void SysTick_Handler(void)
{
}
#endif

static void system_init(void)
{
    void SystemCoreClockUpdate (void);
    
    SystemCoreClockUpdate();

		stdio_init_all();

#if defined(__PERF_COUNTER__) && __PERF_COUNTER__
    init_cycle_counter(false);
#endif

#if defined(RTE_Compiler_EventRecorder) && defined(RTE_Compiler_IO_STDOUT_EVR)
    EventRecorderInitialize(0, 1);
#endif


    if (cyw43_arch_init()) {
        printf("Wi-Fi init failed");
    }
    
}

#define TOP         (0x1F)

#ifndef ABS
#   define ABS(__N)    ((__N) < 0 ? -(__N) : (__N))
#endif
#ifndef _BV
#   define _BV(__N)    ((uint32_t)1<<(__N))
#endif


/*! \brief set the 16-level led gradation
 *! \param hwLevel gradation
 *! \return none
 */
static
void set_led_gradation(uint16_t hwLevel)
{
    static uint16_t s_hwCounter = 0;
    
    if (hwLevel >= s_hwCounter) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
    } else {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
    }
    
    s_hwCounter++;
    s_hwCounter &= TOP;
}

/*void breath_led(void)
{
    static uint16_t s_hwCounter = 0;
    static int16_t s_nGray = (TOP >> 1);
    
    s_hwCounter++;
    if (!(s_hwCounter & (_BV(7)-1))) {
        s_nGray++; 
        if (s_nGray == TOP) {
            s_nGray = 0;
        }
    }
    
    set_led_gradation(ABS(s_nGray - (TOP >> 1)));
}*/

void breath_led(void)
{
    // Turn LED on
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
    sleep_ms(2); 
    
    // Turn LED off
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
	
		watchdog_update();
}

// WiFi credentials
#define WIFI_SSID "NOTHING Phone (2)"
#define WIFI_PASSWORD "main1002"

// Server details
#define SERVER_HOST "httpbin.org"
#define SERVER_IP "10.30.170.158"  // Replace with actual IP or use DNS
#define SERVER_PORT 3000

float value;
char TITLE[128];

// Connection state
typedef struct {
    struct tcp_pcb *pcb;
    bool complete;
} http_state_t;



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
		snprintf(json_data, sizeof(json_data), "{\"%s\":%f}", TITLE, value);
    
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
	
		value = v;
		strcpy(TITLE, title);
	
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
bool led_state = true;
struct repeating_timer timer;

bool repeating_timer_callback(__unused struct repeating_timer *t) {
		led_state = !led_state;
    gpio_put(2, led_state);
    return true;
}

void setup(){
	gpio_init(2);
	gpio_set_dir(2, 1);
	gpio_put(2, 1);
	
	sleep_ms(500);
	add_repeating_timer_ms(100, repeating_timer_callback, NULL, &timer);
	
	
	//blink(2);
}

void close(){
	gpio_put(2,0);
	gpio_deinit(2);
}

void waiting(int n){
	gpio_init(3);
	gpio_set_dir(3, 1);
	
	for (int i=0; i<n; i++){
		gpio_put(3,1);
		sleep_ms(500);
		gpio_put(3,0);
		sleep_ms(500);
		watchdog_update();
	}
	
	gpio_deinit(3);
	
}

void mq7(){
	 
 
    // Make sure GPIO is high-impedance, no pullups etc
    // Select ADC input 0 (GPIO26)
    adc_select_input(0);
	
		//waiting(20);
        // 12-bit conversion, assume max value == ADC_VREF == 3.3 V
		const float conversion_factor = 3.3f / (1 << 12);
		uint16_t result = adc_read();
		printf("Raw value: 0x%03x, voltage: %f V\n", result, result * conversion_factor);
		
		http_post(SERVER_IP, "MQ7", result);
}

void mq2(){
 
    // Make sure GPIO is high-impedance, no pullups etc
    // Select ADC input 0 (GPIO26)
    adc_select_input(1);
	
		//waiting(20);
        // 12-bit conversion, assume max value == ADC_VREF == 3.3 V
		const float conversion_factor = 3.3f / (1 << 12);
		uint16_t result = adc_read();
		printf("Raw value: 0x%03x, voltage: %f V\n", result, result * conversion_factor);
		
		http_post(SERVER_IP, "MQ2", result);
}




#define UART_ID uart0
#define BAUD_RATE 9600
#define DATA_BITS 8
#define STOP_BITS 1
#define PARITY    UART_PARITY_NONE

// We are using pins 0 and 1, but see the GPIO function select table in the
// datasheet for information on which other pins can be used.
#define UART_TX_PIN 0
#define UART_RX_PIN 1


void sds011(int debug){
	
	
	uart_init(UART_ID, BAUD_RATE);
	
	//waiting(30);

    // Set the TX and RX pins by using the function select on the GPIO
    // Set datasheet for more information on function select
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);
	
		uart_set_format(UART_ID, 8, 1, UART_PARITY_NONE);
	
		uint8_t buffer[20];
		uart_read_blocking(UART_ID, buffer, 20);
		
		char message[10];
	
		http_post(SERVER_IP, "SDS011 data", 0);
		
		
		if (debug){
		for (int i = 0; i < 20; i++) {
						snprintf(message, sizeof(message), "DATA %d", i);
            http_post(SERVER_IP, message, buffer[i]);
        }
			}
		
		int i = 0;
		for (i = 0; i<20; i++){
			if (buffer[i] == 170) break;
		}
		
		if (i<11){
			uint8_t a = buffer[i+2];
			uint8_t b = buffer[i+3];
			
			uint8_t c = buffer[i+4];
			uint8_t d = buffer[i+5];
			
			uint16_t combined1 = (uint16_t)a | ((uint16_t)b << 8);
			uint16_t combined2 = (uint16_t)c | ((uint16_t)d << 8);
			
			if (debug){
			http_post(SERVER_IP, "A", a);
			http_post(SERVER_IP, "B", b);
			http_post(SERVER_IP, "C", c);
			http_post(SERVER_IP, "D", d);
			}
			
			http_post(SERVER_IP, "PM2.5", combined1);
			http_post(SERVER_IP, "PM10", combined2);
		}
		
		else{
			http_post(SERVER_IP, "INVALID DATA", 0);
		}
		
	uart_deinit(uart0);
}

void acd10(){
	
	uart_init(uart1, 1200);

	//waiting(10);

    gpio_set_function(8, GPIO_FUNC_UART);
    gpio_set_function(9, GPIO_FUNC_UART);
	
		uart_set_format(uart1, 8, 1, UART_PARITY_NONE);
	
		uint8_t send[5] = {0xFE, 0xA6, 0x00, 0x01, 0xA7};
		uint8_t buffer[20];
		
		waiting(2);
		
		uart_write_blocking(uart1, send, 5);

		uart_read_blocking(uart1, buffer, 2);
		
		waiting(2);
		
		char message[10];
	
		http_post(SERVER_IP, "ACD10 data", 0);
		
	
		for (int i = 0; i < 20; i++) {
						snprintf(message, sizeof(message), "DATA %d", i);
            http_post(SERVER_IP, message, buffer[i]);
        }
		uart_deinit(uart1);
}


void bmp180(){
		
		waiting(20);
	
		i2c_init(i2c0, 100 * 1000);
    gpio_init(16);
    gpio_init(17);
    gpio_set_function(16, GPIO_FUNC_I2C);
    gpio_set_function(17, GPIO_FUNC_I2C);
    // Don't forget the pull ups!
    gpio_pull_up(16);
    gpio_pull_up(17);

    // Pass in the I²C driver (important for dual-core code)
    bmp180_t bmp = bmp180_init(i2c0);

    // Check if BMP can initialize
    if (bmp180_begin(&bmp))
    {
        // Enable temperature measurings
        bmp180_set_temperature_measuring(&bmp, 1);

        // Enable pressure measurings
        bmp180_set_pressure_measuring(&bmp, 1);

        //with an oversampling rate of 3
        // You can choose from 0 (lowest) to 3 (highest), which will
        // differ in the delay time
        bmp180_set_pressure_sampling(&bmp, 3);
    }
    else
    {
        printf("Error! The BMP180 could not be initialized.");

        waiting(2);
    }
        // BMP fetches all the data | I²C bus is only used here
        bmp180_event(&bmp);
				
			
				http_post(SERVER_IP, "TEMPERATURE", bmp180_get_temperature_c(&bmp));
			http_post(SERVER_IP, "PRESSURE", bmp180_get_pressure(&bmp));
			http_post(SERVER_IP, "ALTITIUDE", bmp180_get_altitude(&bmp, 1013.25));
        // Print all the measurements
		
		gpio_deinit(16);
		gpio_deinit(17);
		i2c_deinit(i2c0);
}

int main() {
		watchdog_enable(8000, 1);
	
    stdio_init_all();
    sleep_ms(2000);
		watchdog_update();
	
		setup();
	
		watchdog_update();
	
		setup_wifi();
	
		watchdog_update();
	
		gpio_init(14);
		gpio_set_dir(14, 1);
	
		gpio_init(15);
		gpio_set_dir(15, 1);
	
		adc_init();
		adc_gpio_init(26);  
		adc_gpio_init(27);
		
		watchdog_update();
		
		while (1){
		gpio_put(14,0);
		gpio_put(15, 1);
		watchdog_update();
		
			waiting(30);
		watchdog_update();
		
		sds011(0);
		
		gpio_put(14,1);
		gpio_put(15, 0);
		watchdog_update();
		waiting(30);
		watchdog_update();
		
		bmp180();
			watchdog_update();
		mq7();
			watchdog_update();
		mq2();
		watchdog_update();
			
			waiting(10);
			watchdog_update();
		}
		
		gpio_deinit(15);
		gpio_deinit(14);

		close_wifi();
		close();
}