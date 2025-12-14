#ifndef SENSORS_H
#define SENSORS_H

// Helper for delay with watchdog
void waiting(int n);

// Sensor functions
void mq7(void);
void mq2(void);
void sds011(int debug);
void acd10(void);
void bmp180_sensor(void);

#endif
