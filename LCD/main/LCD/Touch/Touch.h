#ifndef TOUCH_H
#define TOUCH_H

#include "sdkconfig.h"
#include "driver/gpio.h"
#include <stdint.h>
#include <stdbool.h>

#define T_IRQ  ((gpio_num_t)CONFIG_APP_TOUCH_IRQ)
#define T_DO   ((gpio_num_t)CONFIG_APP_TOUCH_DO)
#define T_DIN  ((gpio_num_t)CONFIG_APP_TOUCH_DIN)
#define T_CS   ((gpio_num_t)CONFIG_APP_TOUCH_CS)
#define T_CLK  ((gpio_num_t)CONFIG_APP_TOUCH_CLK)

#define TOUCH_X_MAX  320
#define TOUCH_Y_MAX  240

void Touch_Init(void);

/* 读取原始 ADC 值（12bit, 0-4095），用于校准 */
bool Touch_ReadRaw(uint16_t *raw_x, uint16_t *raw_y);

/* 读取校准后的屏幕坐标 */
bool Touch_Read(uint16_t *x, uint16_t *y);

/* 设置校准参数：x = a*raw_x + b,  y = c*raw_y + d */
void Touch_SetCalibration(float a, float b, float c, float d);

#endif
