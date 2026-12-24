#ifndef IAP_STATE_H
#define IAP_STATE_H

#include <stdbool.h>
#include <stdint.h>

#define IAP_STATE_PAGE_ADDR        0x08003C00UL
#define IAP_STATE_PAGE_SIZE        0x00000400UL
#define IAP_STATE_RECORD_SIZE      16U
#define IAP_STATE_SLOT_COUNT       64U
#define IAP_STATE_MAX_TRIES        3U
#define IAP_STATE_MAGIC            0x50494150UL
#define IAP_STATE_LEGACY_FLAG_ADDR 0x08003FFEUL
#define IAP_STATE_LEGACY_VALID     0xA55AUL

typedef enum {
  IAP_STATE_INVALID = 0x0000,
  IAP_STATE_UPGRADING = 0x0001,
  IAP_STATE_TRIAL = 0x0002,
  IAP_STATE_CONFIRMED = 0x0003,
  IAP_STATE_RECOVERY = 0x0004,
} iap_state_t;

typedef struct {
  uint32_t magic;
  uint32_t seq;
  uint16_t state;
  uint16_t boot_count;
  uint16_t crc16;
  uint16_t reserved;
} iap_state_record_t;

void IapState_Load(void);
iap_state_t IapState_Current(void);
bool IapState_HasRecord(void);
bool IapState_Append(iap_state_t state, uint16_t boot_count);
bool IapState_BeginUpgrade(void);
bool IapState_MarkTrialReady(void);
bool IapState_NextTrialBoot(void);
bool IapState_ConfirmFromApp(void);
bool IapState_MarkRecovery(void);

#endif
