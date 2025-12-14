#include "sensors.h"
#include "network.h"
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/uart.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "BMP180.h"
#include <stdio.h>

void waiting(int n){
    gpio_init(3);
    gpio_set_dir(3, GPIO_OUT);
	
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
	
    // 12-bit conversion, assume max value == ADC_VREF == 3.3 V
    const float conversion_factor = 3.3f / (1 << 12);
    uint16_t result = adc_read();
    printf("Raw value: 0x%03x, voltage: %f V\n", result, result * conversion_factor);
		
    http_post(SERVER_IP, "MQ2", result);
}

#define UART_ID uart0
#define BAUD_RATE 9600
// We are using pins 0 and 1, but see the GPIO function select table in the
// datasheet for information on which other pins can be used.
#define UART_TX_PIN 0
#define UART_RX_PIN 1

void sds011(int debug){
    uart_init(UART_ID, BAUD_RATE);
	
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

void bmp180_sensor(){
    waiting(20);
	
    i2c_init(i2c0, 100 * 1000);
    gpio_init(16);
    gpio_init(17);
    gpio_set_function(16, GPIO_FUNC_I2C);
    gpio_set_function(17, GPIO_FUNC_I2C);
    // Don't forget the pull ups!
    gpio_pull_up(16);
    gpio_pull_up(17);

    // Pass in the I2C driver
    bmp180_t bmp = bmp180_init(i2c0);

    // Check if BMP can initialize
    if (bmp180_begin(&bmp))
    {
        // Enable temperature measurings
        bmp180_set_temperature_measuring(&bmp, 1);

        // Enable pressure measurings
        bmp180_set_pressure_measuring(&bmp, 1);

        //with an oversampling rate of 3
        bmp180_set_pressure_sampling(&bmp, 3);
    }
    else
    {
        printf("Error! The BMP180 could not be initialized.");
        waiting(2);
    }
    
    // BMP fetches all the data | I2C bus is only used here
    bmp180_event(&bmp);
				
    http_post(SERVER_IP, "TEMPERATURE", bmp180_get_temperature_c(&bmp));
    http_post(SERVER_IP, "PRESSURE", bmp180_get_pressure(&bmp));
    http_post(SERVER_IP, "ALTITIUDE", bmp180_get_altitude(&bmp, 1013.25));
		
    gpio_deinit(16);
    gpio_deinit(17);
    i2c_deinit(i2c0);
}
