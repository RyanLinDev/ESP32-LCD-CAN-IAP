#ifndef APP_HEALTH_H
#define APP_HEALTH_H

#include <stdbool.h>
#include <stdint.h>

#define APP_HEALTH_BIT_CAN         (1UL << 0)
#define APP_HEALTH_BIT_ENV         (1UL << 1)
#define APP_HEALTH_BIT_MPU6050     (1UL << 2)
#define APP_HEALTH_BIT_ULTRASONIC  (1UL << 3)

void AppHealth_Mark(uint32_t bits);
bool AppHealth_IsHealthy(uint32_t timeout_ms);

#endif
