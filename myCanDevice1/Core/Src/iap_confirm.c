#include "iap_confirm.h"

#include "app_health.h"
#include "iap_state.h"
#include "kernel.h"
#include "main.h"

#define IAP_CONFIRM_POLL_MS          100U
#define IAP_CONFIRM_HEALTH_TIMEOUT_MS 3000U
#define IAP_CONFIRM_STABLE_MS        10000U

void StartIapConfirmTask(void* argument) {
  (void)argument;
  uint32_t stable_since = 0U;
  bool stable = false;

  for (;;) {
    const iap_state_t state = IapState_Current();
    if (state == IAP_STATE_CONFIRMED) {
      break;
    }
    if (state == IAP_STATE_TRIAL &&
        AppHealth_IsHealthy(IAP_CONFIRM_HEALTH_TIMEOUT_MS)) {
      const uint32_t now = HAL_GetTick();
      if (!stable) {
        stable = true;
        stable_since = now;
      } else if ((uint32_t)(now - stable_since) >= IAP_CONFIRM_STABLE_MS) {
        if (IapState_ConfirmFromApp()) {
          break;
        }
      }
    } else {
      stable = false;
    }
    task_delay(IAP_CONFIRM_POLL_MS);
  }

  for (;;) {
    task_delay(1000U);
  }
}
