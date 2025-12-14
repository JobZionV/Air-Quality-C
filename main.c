#include "pico/stdlib.h"
#include "pico/stdio.h"
#include "hardware/watchdog.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"

#include "network.h"
#include "sensors.h"

bool led_state = true;
struct repeating_timer timer;

bool repeating_timer_callback(__unused struct repeating_timer *t) {
    led_state = !led_state;
    gpio_put(2, led_state);
    return true;
}

void setup(){
    gpio_init(2);
    gpio_set_dir(2, GPIO_OUT);
    gpio_put(2, 1);
	
    sleep_ms(500);
    add_repeating_timer_ms(100, repeating_timer_callback, NULL, &timer);
}

void close(){
    gpio_put(2,0);
    gpio_deinit(2);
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
    gpio_set_dir(14, GPIO_OUT);
	
    gpio_init(15);
    gpio_set_dir(15, GPIO_OUT);
	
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
		
        bmp180_sensor();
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
