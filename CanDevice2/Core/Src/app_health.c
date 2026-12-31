#include "app_health.h"

#include "main.h"

#define APP_HEALTH_REQUIRED_MASK \
  (APP_HEALTH_BIT_CAN | APP_HEALTH_BIT_MPU6050 | APP_HEALTH_BIT_ULTRASONIC)
#define APP_HEALTH_SLOT_COUNT 4U

static volatile uint32_t s_last_tick[APP_HEALTH_SLOT_COUNT];
static volatile uint8_t s_seen[APP_HEALTH_SLOT_COUNT];

void AppHealth_Mark(uint32_t bits) {
  const uint32_t now = HAL_GetTick();
  for (uint32_t i = 0U; i < APP_HEALTH_SLOT_COUNT; ++i) {
    if ((bits & (1UL << i)) != 0U) {
      s_last_tick[i] = now;
      s_seen[i] = 1U;
    }
  }
}

bool AppHealth_IsHealthy(uint32_t timeout_ms) {
  const uint32_t now = HAL_GetTick();
  for (uint32_t i = 0U; i < APP_HEALTH_SLOT_COUNT; ++i) {
    if ((APP_HEALTH_REQUIRED_MASK & (1UL << i)) == 0U) {
      continue;
    }
    if (s_seen[i] == 0U ||
        (uint32_t)(now - s_last_tick[i]) > timeout_ms) {
      return false;
    }
  }
  return true;
}
