#include "hal/sdcard.h"
#include <Arduino.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#include <driver/sdmmc_host.h>
#include "hal/pins.h"

static sdmmc_card_t* card = nullptr;
static esp_err_t lastErr = ESP_ERR_INVALID_STATE;

// Same call sequence as Waveshare's official example (02_Example/Arduino/04_SD_Card/sdcard_bsp.cpp).
bool sdMount() {
    if (card) return true;
    esp_vfs_fat_sdmmc_mount_config_t mount = {};
    mount.format_if_mount_failed = false;  // never format a user's card
    mount.max_files = 5;
    mount.allocation_unit_size = 16 * 1024;

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;  // 20 MHz: more forgiving than high-speed

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;
    slot.clk = (gpio_num_t)PIN_SD_CLK;
    slot.cmd = (gpio_num_t)PIN_SD_CMD;
    slot.d0 = (gpio_num_t)PIN_SD_D0;

    lastErr = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &mount, &card);
    if (lastErr != ESP_OK) card = nullptr;
    return lastErr == ESP_OK;
}

bool sdRemount() {
    if (card) {
        esp_vfs_fat_sdcard_unmount("/sdcard", card);  // errors are expected when the card is already gone
        card = nullptr;
    }
    return sdMount();
}

uint64_t sdFreeBytes() {
    if (!card) return 0;
    uint64_t total = 0, freeB = 0;
    if (esp_vfs_fat_info("/sdcard", &total, &freeB) != ESP_OK) return 0;
    return freeB;
}

const char* sdLastError() { return esp_err_to_name(lastErr); }
