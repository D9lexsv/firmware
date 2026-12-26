#include "core/powerSave.h"
#include "core/utils.h"
#include "hal/bright/bright.h"
#include <interface.h>

/***************************************************************************************
** Function name: _setup_gpio()
** Location: main.cpp
** Description:   initial setup for the device
***************************************************************************************/
void _setup_gpio() {
    bruceConfigPins.i2c_bus = {(gpio_num_t)8, (gpio_num_t)46}; // sda, scl (Grove)
    bruceConfigPins.rfTx = 8;
    bruceConfigPins.rfRx = 46;
    bruceConfigPins.irTx = 40;
    bruceConfigPins.irRx = 46;
    bruceConfigPins.rotation = 1;
    bruceConfigPins.uart_bus = {(gpio_num_t)46, (gpio_num_t)8};   // rx, tx
    bruceConfigPins.gps_bus = {(gpio_num_t)46, (gpio_num_t)8};    // rx, tx
    bruceConfigPins.badusb_bus = {(gpio_num_t)46, (gpio_num_t)8}; // rx, tx (CH9329)
    // Board's default/generic SPI bus (used by drivers without their own bus, e.g. RC522-SPI)
    bruceConfigPins.outer_bus = {(gpio_num_t)12, (gpio_num_t)13, (gpio_num_t)11, (gpio_num_t)10};
    bruceConfigPins.PN532_bus = {(gpio_num_t)12, (gpio_num_t)13, (gpio_num_t)11, (gpio_num_t)10};
    bruceConfigPins.CC1101_bus = {
        (gpio_num_t)12, (gpio_num_t)13, (gpio_num_t)11, (gpio_num_t)10, (gpio_num_t)9, GPIO_NUM_NC
    }; // sck,miso,mosi,cs,gdo0,gdo2


    pinMode(0, INPUT_PULLUP); // BOOT: short = next, long = select
    pinMode(1, INPUT_PULLUP); // optional button: previous
    pinMode(2, INPUT_PULLUP); // optional button: back
}

void _post_setup_gpio() {
    hal_bright_attach(TFT_BL);
    hal_bright_set(TFT_BL, 100);
}

/*********************************************************************
** Function: setBrightness
** location: settings.cpp
** set brightness value
**********************************************************************/
void _setBrightness(uint8_t brightval) { hal_bright_set(TFT_BL, brightval); }

/*********************************************************************
** Function: InputHandler
** Handles the variables PrevPress, NextPress, SelPress, AnyKeyPress and EscPress
**********************************************************************/
void InputHandler(void) {
    static unsigned long last = 0;
    checkPowerSaveTime();
    if (millis() - last < 200 && !LongPress) return;

    bool boot = digitalRead(0) == LOW;
    bool prev = digitalRead(1) == LOW;
    bool back = digitalRead(2) == LOW;
    if (!boot && !prev && !back) return;

    last = millis();
    if (wakeUpScreen()) return;
    AnyKeyPress = true;

    if (prev) PrevPress = true;
    else if (back) EscPress = true;
    else {
        unsigned long t = millis();
        while (digitalRead(0) == LOW && millis() - t < 600) delay(10);
        if (digitalRead(0) == LOW) {
            SelPress = true;
            while (digitalRead(0) == LOW) delay(10);
        } else NextPress = true;
        last = millis();
    }
}

/*********************************************************************
** Function: powerOff
** location: mykeyboard.cpp
** Turns off the device (or try to)
**********************************************************************/
void powerOff() {}

/*********************************************************************
** Function: checkReboot
** location: mykeyboard.cpp
** Btn logic to turnoff the device (name is odd btw)
**********************************************************************/
void checkReboot() {}
