#include "iap_state.h"

#include "main.h"
#include "stm32f1xx_hal_flash.h"
#include "stm32f1xx_hal_flash_ex.h"

#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(iap_state_record_t) == IAP_STATE_RECORD_SIZE,
               "iap_state_record_t must be 16 bytes");
_Static_assert(offsetof(iap_state_record_t, crc16) == 12U,
               "crc16 must cover the first 12 bytes");

static iap_state_t s_state = IAP_STATE_INVALID;
static uint16_t s_boot_count = 0U;
static uint32_t s_last_seq = 0U;
static bool s_has_record = false;
static bool s_loaded = false;

static uint16_t crc16_modbus(const uint8_t* data, uint32_t length) {
  uint16_t crc = 0xFFFFU;
  while (length-- != 0U) {
    crc ^= *data++;
    for (uint8_t i = 0U; i < 8U; ++i) {
      crc = (crc & 1U) != 0U ? (uint16_t)((crc >> 1) ^ 0xA001U)
                             : (uint16_t)(crc >> 1);
    }
  }
  return crc;
}

static uint32_t slot_addr(uint32_t index) {
  return IAP_STATE_PAGE_ADDR + index * IAP_STATE_RECORD_SIZE;
}

static bool slot_is_erased(uint32_t address) {
  for (uint32_t i = 0U; i < IAP_STATE_RECORD_SIZE; ++i) {
    if (*(volatile const uint8_t*)(address + i) != 0xFFU) {
      return false;
    }
  }
  return true;
}

static bool record_is_valid(const iap_state_record_t* record) {
  if (record->magic != IAP_STATE_MAGIC || record->seq == 0U ||
      record->state < (uint16_t)IAP_STATE_UPGRADING ||
      record->state > (uint16_t)IAP_STATE_RECOVERY ||
      record->boot_count > IAP_STATE_MAX_TRIES ||
      record->reserved != 0xFFFFU) {
    return false;
  }
  const uint16_t expected =
      crc16_modbus((const uint8_t*)record, offsetof(iap_state_record_t, crc16));
  return record->crc16 == expected;
}

static void scan_log(void) {
  s_state = IAP_STATE_INVALID;
  s_boot_count = 0U;
  s_last_seq = 0U;
  s_has_record = false;

  for (uint32_t i = 0U; i < IAP_STATE_SLOT_COUNT; ++i) {
    const uint32_t address = slot_addr(i);
    if (slot_is_erased(address)) {
      continue;
    }

    uint8_t raw[IAP_STATE_RECORD_SIZE];
    for (uint32_t j = 0U; j < IAP_STATE_RECORD_SIZE; ++j) {
      raw[j] = *(volatile const uint8_t*)(address + j);
    }

    iap_state_record_t record;
    memcpy(&record, raw, sizeof(record));
    if (!record_is_valid(&record)) {
      continue;
    }
    if (!s_has_record || record.seq > s_last_seq) {
      s_state = (iap_state_t)record.state;
      s_boot_count = record.boot_count;
      s_last_seq = record.seq;
      s_has_record = true;
    }
  }
}

static void ensure_loaded(void) {
  if (!s_loaded) {
    IapState_Load();
  }
}

static bool program_record(uint32_t address, const iap_state_record_t* record) {
  uint8_t raw[IAP_STATE_RECORD_SIZE];
  memcpy(raw, record, sizeof(raw));

  if (HAL_FLASH_Unlock() != HAL_OK) {
    return false;
  }
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);

  bool ok = true;
  for (uint32_t i = 0U; i < IAP_STATE_RECORD_SIZE; i += 2U) {
    const uint16_t half_word =
        (uint16_t)raw[i] | ((uint16_t)raw[i + 1U] << 8);
    if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, address + i, half_word) !=
        HAL_OK) {
      ok = false;
      break;
    }
  }
  if (ok) {
    for (uint32_t i = 0U; i < IAP_STATE_RECORD_SIZE; i += 2U) {
      const uint16_t expected =
          (uint16_t)raw[i] | ((uint16_t)raw[i + 1U] << 8);
      if (*(volatile const uint16_t*)(address + i) != expected) {
        ok = false;
        break;
      }
    }
  }
  HAL_FLASH_Lock();
  return ok;
}

static bool erase_state_page(void) {
  FLASH_EraseInitTypeDef erase = {0};
  uint32_t page_error = 0U;

  if (HAL_FLASH_Unlock() != HAL_OK) {
    return false;
  }
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);
  erase.TypeErase = FLASH_TYPEERASE_PAGES;
  erase.Banks = FLASH_BANK_1;
  erase.PageAddress = IAP_STATE_PAGE_ADDR;
  erase.NbPages = 1U;
  const HAL_StatusTypeDef status = HAL_FLASHEx_Erase(&erase, &page_error);
  HAL_FLASH_Lock();
  return status == HAL_OK;
}

void IapState_Load(void) {
  scan_log();
  s_loaded = true;
}

iap_state_t IapState_Current(void) {
  ensure_loaded();
  return s_state;
}

bool IapState_HasRecord(void) {
  ensure_loaded();
  return s_has_record;
}

bool IapState_Append(iap_state_t state, uint16_t boot_count) {
  if (state < IAP_STATE_UPGRADING || state > IAP_STATE_RECOVERY ||
      boot_count > IAP_STATE_MAX_TRIES) {
    return false;
  }
  ensure_loaded();

  int32_t free_slot = -1;
  for (uint32_t i = 0U; i < IAP_STATE_SLOT_COUNT; ++i) {
    if (slot_is_erased(slot_addr(i))) {
      free_slot = (int32_t)i;
      break;
    }
  }

  bool erased = false;
  if (free_slot < 0) {
    if (!erase_state_page()) {
      return false;
    }
    erased = true;
    free_slot = 0;
  }

  iap_state_record_t record;
  memset(&record, 0, sizeof(record));
  record.magic = IAP_STATE_MAGIC;
  record.seq = s_last_seq + 1U;
  if (record.seq == 0U) {
    record.seq = 1U;
  }
  record.state = (uint16_t)state;
  record.boot_count = boot_count;
  record.reserved = 0xFFFFU;
  record.crc16 =
      crc16_modbus((const uint8_t*)&record, offsetof(iap_state_record_t, crc16));

  if (!program_record(slot_addr((uint32_t)free_slot), &record)) {
    if (erased) {
      s_state = IAP_STATE_INVALID;
      s_boot_count = 0U;
      s_last_seq = 0U;
      s_has_record = false;
    }
    return false;
  }

  s_state = state;
  s_boot_count = boot_count;
  s_last_seq = record.seq;
  s_has_record = true;
  return true;
}

bool IapState_BeginUpgrade(void) {
  return IapState_Append(IAP_STATE_UPGRADING, 0U);
}

bool IapState_MarkTrialReady(void) {
  return IapState_Append(IAP_STATE_TRIAL, 0U);
}

bool IapState_NextTrialBoot(void) {
  ensure_loaded();
  if (s_state != IAP_STATE_TRIAL) {
    return false;
  }
  if (s_boot_count >= IAP_STATE_MAX_TRIES) {
    (void)IapState_Append(IAP_STATE_RECOVERY, 0U);
    return false;
  }
  const uint16_t next_count = (uint16_t)(s_boot_count + 1U);
  return IapState_Append(IAP_STATE_TRIAL, next_count);
}

bool IapState_ConfirmFromApp(void) {
  ensure_loaded();
  if (s_state == IAP_STATE_CONFIRMED) {
    return true;
  }
  if (s_state != IAP_STATE_TRIAL) {
    return false;
  }
  return IapState_Append(IAP_STATE_CONFIRMED, 0U);
}

bool IapState_MarkRecovery(void) {
  return IapState_Append(IAP_STATE_RECOVERY, 0U);
}
