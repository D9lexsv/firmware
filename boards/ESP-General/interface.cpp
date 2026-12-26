#include "core/powerSave.h"
#include "core/utils.h"
#include "hal/bright/bright.h"
#include <Preferences.h>
#include <globals.h>
#include <interface.h>

// 5-way OSD joystick (resistor ladder): GPIO1 + GND, external 10k from GPIO1 to 3V3
#define JOY_PIN 1
enum { J_IDLE, J_UP, J_DOWN, J_LEFT, J_RIGHT, J_OK, J_COUNT };
static int joyMv[J_COUNT];
static bool joyReady = false;

static int joyRead() {
    int sum = 0;
    for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(JOY_PIN);
    return sum / 8;
}

static int joyKey() {
    if (!joyReady) return J_IDLE;
    int a = joyRead();
    delay(15);
    int b = joyRead();
    if (abs(a - b) > 40) return J_IDLE; // still bouncing
    int best = J_IDLE;
    for (int i = 1; i < J_COUNT; i++)
        if (abs(b - joyMv[i]) < abs(b - joyMv[best])) best = i;
    return abs(b - joyMv[best]) < 120 ? best : J_IDLE;
}

static void joyScreen(const char *a, const char *b = "") {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(0, 50);
    tft.println(a);
    tft.println(b);
}

// Waits for a stable press, returns its voltage or -1 after 20 s
static int joyWaitPress(int idle) {
    unsigned long start = millis();
    while (millis() - start < 20000) {
        int a = joyRead();
        delay(60);
        int b = joyRead();
        if (abs(a - idle) > 100 && abs(a - b) < 30) {
            unsigned long held = millis();
            while (abs(joyRead() - idle) > 60 && millis() - held < 5000) delay(20);
            delay(200);
            return b;
        }
    }
    return -1;
}

static void joyCalibrate() {
    const char *names[J_COUNT] = {"", "UP", "DOWN", "LEFT", "RIGHT", "OK (center)"};
    joyScreen("Joystick setup", "Do not touch...");
    delay(1500);
    int mv[J_COUNT];
    mv[J_IDLE] = joyRead();
    for (int i = 1; i < J_COUNT; i++) {
        joyScreen("Press and release:", names[i]);
        mv[i] = joyWaitPress(mv[J_IDLE]);
        if (mv[i] < 0) {
            joyScreen("Joystick skipped", "(no signal)");
            delay(1500);
            return;
        }
        for (int k = 1; k < i; k++) {
            if (abs(mv[i] - mv[k]) < 60) {
                joyScreen("Same signal twice", "Reset and retry");
                delay(3000);
                return;
            }
        }
    }
    memcpy(joyMv, mv, sizeof(joyMv));
    Preferences prefs;
    prefs.begin("joy", false);
    prefs.putBytes("mv", joyMv, sizeof(joyMv));
    prefs.end();
    joyReady = true;
    joyScreen("Saved!");
    delay(1000);
}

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
    pinMode(JOY_PIN, INPUT);
}

void _post_setup_gpio() {
    hal_bright_attach(TFT_BL);
    hal_bright_set(TFT_BL, 100);

    Preferences prefs;
    prefs.begin("joy", true);
    joyReady = prefs.getBytes("mv", joyMv, sizeof(joyMv)) == sizeof(joyMv);
    prefs.end();

    if (joyReady) {
        joyScreen("Press BOOT now to", "recalibrate keys");
        unsigned long start = millis();
        bool again = false;
        while (millis() - start < 1500 && !again) again = digitalRead(0) == LOW;
        if (again) joyCalibrate();
    } else {
        joyCalibrate();
    }
    tft.fillScreen(TFT_BLACK);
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
    int key = joyKey();
    if (!boot && key == J_IDLE) return;

    last = millis();
    if (wakeUpScreen()) return;
    AnyKeyPress = true;

    if (key == J_LEFT) PrevPress = true;
    else if (key == J_RIGHT) NextPress = true;
    else if (key == J_UP) UpPress = true;
    else if (key == J_DOWN) DownPress = true;
    else if (key == J_OK) {
        // short = select, hold = back
        unsigned long t = millis();
        while (joyKey() == J_OK && millis() - t < 600) delay(10);
        if (millis() - t >= 600) {
            EscPress = true;
            while (joyKey() == J_OK) delay(10);
        } else SelPress = true;
        last = millis();
    } else {
        // BOOT: short = next, long = select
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
