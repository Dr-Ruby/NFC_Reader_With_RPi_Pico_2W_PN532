// Yizuo Chen
// PN532 I2C Debug Reader for Raspberry Pi Pico 2W (I2C0)
// Uses GP4 = SDA, GP5 = SCL

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h" 

#include "piconfc.h"
#include "piconfc_PN532.h"

#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5

// ---- Added defines ----
#define LED_PIN         16
#define BUZZER_PIN      13
#define PWM_FREQ_HZ     2000

// ---- Added PWM setup like your led_buzzer.c ----
void setup_pwm(uint pin, uint freq_hz) {
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);
    uint chan  = pwm_gpio_to_channel(pin);

    uint32_t clock = 125000000;
    uint32_t wrap  = clock / freq_hz - 1;

    pwm_set_wrap(slice, wrap);
    pwm_set_chan_level(slice, chan, wrap / 2);
    pwm_set_enabled(slice, false);
}

void buzzer_on()  { pwm_set_enabled(pwm_gpio_to_slice_num(BUZZER_PIN), true);  }
void buzzer_off() { pwm_set_enabled(pwm_gpio_to_slice_num(BUZZER_PIN), false); }


int main() {
    stdio_init_all();
    sleep_ms(300);

    printf("=========================================\n");
    printf("  PN532 I2C Full Debug Reader \n");
    printf("  Pico 2W + PN532 (I2C0)\n");
    printf("=========================================\n\n");

    // ---- LED init ----
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_put(LED_PIN, 0);

    // ---- Buzzer PWM setup ----
    setup_pwm(BUZZER_PIN, PWM_FREQ_HZ);

    // --- force pins into I2C mode BEFORE piconfc_init ---
    printf("[DEBUG] Forcing GP4/GP5 into I2C mode...\n");
    i2c_init(i2c0, 100000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    // I2C scan
    printf("[I2C SCAN] SDA=GP4  SCL=GP5\n");
    for (int addr = 1; addr < 127; addr++) {
        uint8_t rx;
        int ok = i2c_read_blocking(i2c0, addr, &rx, 1, false);
        if (ok >= 0) {
            printf("[I2C SCAN] Found device at 0x%02X\n", addr);
        }
    }
    printf("[I2C SCAN] Done\n");

    // Init PN532 via piconfc
    printf("[DEBUG] Calling piconfc_init...\n");
    PicoNFCConfig nfc;
    bool ok = piconfc_init(&nfc, i2c0, I2C_SDA_PIN, I2C_SCL_PIN);
    printf("[DEBUG] piconfc_init returned: %d\n", ok);

    if (!ok) {
        printf("[ERROR] piconfc_init FAILED. Check wiring.\n");
        while (1) sleep_ms(1000);
    }

    // Firmware
    printf("[DEBUG] Reading firmware...\n");
    float fw = piconfc_PN532_firmwareVersion(&nfc);
    printf("[DEBUG] PN532 firmware: %.2f\n", fw);
    if (fw <= 0.0f) {
        printf("[ERROR] PN532 not detected.\n");
        while (1) sleep_ms(1000);
    }

    // SAM Configuration
    printf("[DEBUG] Calling SAMConfiguration...\n");
    int sam = piconfc_PN532_SAMConfiguration(&nfc);
    printf("[DEBUG] SAMConfiguration returned: %d\n", sam);
    printf("[INFO] Ready. Tap an ISO14443A NFC tag.\n\n");

    // --- Main Active Poll Loop ---
    while (true) {
        printf("[DEBUG] Polling for tag...\n");

        uint8_t uid[10] = {0};
        uint8_t uid_len = 0;

        bool got = piconfc_PN532_readPassiveTargetID(
            &nfc, PN532_BAUD_ISO14443A, uid, &uid_len, 1000
        );

        if (got && uid_len > 0) {
            printf("[SUCCESS] Tag detected! UID: ");
            for (int i = 0; i < uid_len; i++)
                printf("%02X ", uid[i]);
            printf("\n\n");

            // ---- ADDED: LED + buzzer pulse ----
            gpio_put(LED_PIN, 1);
            buzzer_on();
            sleep_ms(200);
            gpio_put(LED_PIN, 0);
            buzzer_off();
        } else {
            printf("[DEBUG] No tag.\n");
        }

        sleep_ms(400);
    }
}
