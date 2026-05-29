#include <Arduino.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDConsumerControl.h>

extern "C" bool tud_hid_ready(void);

static constexpr uint8_t NUM_ROWS = 6;
static constexpr uint8_t NUM_COLS = 17;

static const uint8_t ROW_PINS[NUM_ROWS] = {39, 21, 35, 36, 37, 38};
static const uint8_t COL_PINS[NUM_COLS] = {14, 13, 12, 11, 10,  9,  8,
                                             7,  6,  5,  4, 15, 16, 17,
                                            18, 40, 41};

#define HID_RAW_LCTRL   0xE0
#define HID_RAW_LSHIFT  0xE1
#define HID_RAW_LALT    0xE2
#define HID_RAW_LGUI    0xE3
#define HID_RAW_RCTRL   0xE4
#define HID_RAW_RSHIFT  0xE5
#define HID_RAW_RALT    0xE6
#define HID_RAW_RGUI    0xE7

#define HID_RAW_ESC     0x29
#define HID_RAW_BKSP    0x2A
#define HID_RAW_TAB     0x2B
#define HID_RAW_ENTER   0x28
#define HID_RAW_CAPS    0x39
#define HID_RAW_SPACE   0x2C
#define HID_RAW_F1      0x3A
#define HID_RAW_F2      0x3B
#define HID_RAW_F3      0x3C
#define HID_RAW_F4      0x3D
#define HID_RAW_F5      0x3E
#define HID_RAW_F6      0x3F
#define HID_RAW_F7      0x40
#define HID_RAW_F8      0x41
#define HID_RAW_F9      0x42
#define HID_RAW_F10     0x43
#define HID_RAW_F11     0x44
#define HID_RAW_F12     0x45
#define HID_RAW_PRTSC   0x46
#define HID_RAW_SCRLK   0x47
#define HID_RAW_PAUSE   0x48
#define HID_RAW_INS     0x49
#define HID_RAW_HOME    0x4A
#define HID_RAW_PGUP    0x4B
#define HID_RAW_DEL     0x4C
#define HID_RAW_END     0x4D
#define HID_RAW_PGDN    0x4E
#define HID_RAW_RIGHT   0x4F
#define HID_RAW_LEFT    0x50
#define HID_RAW_DOWN    0x51
#define HID_RAW_UP      0x52
#define HID_RAW_KEY_P   0x13
#define HID_RAW_KEY_S   0x16

#define CC_MUTE         0x00E2
#define CC_VOL_UP       0x00E9
#define CC_VOL_DOWN     0x00EA
#define CC_MIC_MUTE     0x00CF
#define CC_PLAY_PAUSE   0x00CD
#define CC_STOP         0x00B7
#define CC_PREV_TRACK   0x00B6
#define CC_NEXT_TRACK   0x00B5
#define CC_BROWSER_BACK 0x0224
#define CC_BROWSER_FWD  0x0225
#define CC_SEARCH       0x0221
#define CC_BRIGHT_UP    0x006F
#define CC_BRIGHT_DOWN  0x0070

struct KeyEntry {
    uint8_t type;
    uint8_t code;
};

#define K_NONE      {0, 0}
#define K_RAW(c)    {1, (c)}
#define KEY_TYPE_FN 3

#include "keymap_generated.h"

enum class FnType : uint8_t {
    FN_LOCK_TOGGLE = 0,
    CONSUMER       = 1,
    KB_COMBO       = 2,
    NO_OP          = 3,
};

struct FnRemap {
    uint8_t  triggerCode;
    FnType   fnType;
    uint16_t fnCode;
};

#define COMBO(mod, key)  ((uint16_t)((mod) << 8) | (uint8_t)(key))

static const FnRemap FN_LAYER[] = {
    {HID_RAW_ESC,   FnType::FN_LOCK_TOGGLE, 0},
    {HID_RAW_F1,    FnType::CONSUMER, CC_MUTE},
    {HID_RAW_F2,    FnType::CONSUMER, CC_VOL_DOWN},
    {HID_RAW_F3,    FnType::CONSUMER, CC_VOL_UP},
    {HID_RAW_F4,    FnType::CONSUMER, CC_MIC_MUTE},
    {HID_RAW_F5,    FnType::KB_COMBO, COMBO(HID_RAW_LGUI, HID_RAW_TAB)},
    {HID_RAW_F6,    FnType::KB_COMBO, COMBO(HID_RAW_LGUI, HID_RAW_KEY_P)},
    {HID_RAW_F7,    FnType::CONSUMER, CC_BROWSER_BACK},
    {HID_RAW_F8,    FnType::CONSUMER, CC_BROWSER_FWD},
    {HID_RAW_F9,    FnType::CONSUMER, CC_SEARCH},
    {HID_RAW_F10,   FnType::NO_OP,    0},
    {HID_RAW_F11,   FnType::CONSUMER, CC_BRIGHT_DOWN},
    {HID_RAW_F12,   FnType::CONSUMER, CC_BRIGHT_UP},
    {HID_RAW_LEFT,  FnType::CONSUMER, CC_PREV_TRACK},
    {HID_RAW_RIGHT, FnType::CONSUMER, CC_NEXT_TRACK},
    {HID_RAW_UP,    FnType::CONSUMER, CC_STOP},
    {HID_RAW_DOWN,  FnType::CONSUMER, CC_PLAY_PAUSE},
};

static const FnRemap* findFnRemap(uint8_t code) {
    for (const auto &r : FN_LAYER) {
        if (r.triggerCode == code) return &r;
    }
    return nullptr;
}

static uint8_t  rawRead  [NUM_ROWS][NUM_COLS] = {};
static uint8_t  debState [NUM_ROWS][NUM_COLS] = {};
static uint8_t  prevState[NUM_ROWS][NUM_COLS] = {};
static uint32_t debTimer [NUM_ROWS][NUM_COLS] = {};

static constexpr uint16_t DEBOUNCE_MS = 25;
static bool fn_lock = false;

USBHIDKeyboard        Keyboard;
USBHIDConsumerControl ConsumerControl;

static void scanMatrix() {
    uint32_t now = millis();
    for (uint8_t row = 0; row < NUM_ROWS; row++) {
        digitalWrite(ROW_PINS[row], LOW);
        delayMicroseconds(10);
        for (uint8_t col = 0; col < NUM_COLS; col++) {
            uint8_t raw = !digitalRead(COL_PINS[col]);
            if (raw != rawRead[row][col]) {
                rawRead[row][col]  = raw;
                debTimer[row][col] = now;
            }
            if ((now - debTimer[row][col]) >= DEBOUNCE_MS) {
                debState[row][col] = rawRead[row][col];
            }
        }
        digitalWrite(ROW_PINS[row], HIGH);
    }
}

static bool detectPhysicalFN() {
    for (uint8_t row = 0; row < NUM_ROWS; row++)
        for (uint8_t col = 0; col < NUM_COLS; col++)
            if (debState[row][col] && keymap[row][col].type == KEY_TYPE_FN)
                return true;
    return false;
}

// Rebuild toàn bộ HID report từ debState hiện tại.
// Chỉ gọi khi cần (FN key thay đổi, fn_lock thay đổi, hoặc phím FN-mapped thay đổi).
static void rebuildReport(bool fn_a) {
    Keyboard.releaseAll();
    ConsumerControl.release();

    for (uint8_t row = 0; row < NUM_ROWS; row++) {
        for (uint8_t col = 0; col < NUM_COLS; col++) {
            if (!debState[row][col]) continue;
            const KeyEntry &ke = keymap[row][col];
            if (ke.type == 0 || ke.type == KEY_TYPE_FN) continue;

            if (fn_a && ke.type == 1) {
                const FnRemap *remap = findFnRemap(ke.code);
                if (remap) {
                    switch (remap->fnType) {
                    case FnType::FN_LOCK_TOGGLE:
                        break;
                    case FnType::CONSUMER:
                        ConsumerControl.press(remap->fnCode);
                        break;
                    case FnType::KB_COMBO:
                        Keyboard.pressRaw((remap->fnCode >> 8) & 0xFF);
                        Keyboard.pressRaw(remap->fnCode & 0xFF);
                        break;
                    case FnType::NO_OP:
                        break;
                    }
                    continue;
                }
            }

            if (ke.type == 1) {
                Keyboard.pressRaw(ke.code);
            }
        }
    }
}

static void updateHID() {
    if (memcmp(debState, prevState, sizeof(debState)) == 0) return;

    for (uint8_t r = 0; r < NUM_ROWS; r++)
        for (uint8_t c = 0; c < NUM_COLS; c++)
            if (debState[r][c] != prevState[r][c]) {
                const KeyEntry &ke = keymap[r][c];
                Serial.printf("[%s] R%u C%u type=%u code=0x%02X\n",
                    debState[r][c] ? "DN" : "UP", r, c, ke.type, ke.code);
            }

    if (!tud_hid_ready()) {
        memcpy(prevState, debState, sizeof(debState));
        return;
    }

    bool physical_fn = detectPhysicalFN();
    bool fn_active   = fn_lock ^ physical_fn;
    bool need_rebuild = false;

    // Step 1: detect FN+ESC key-down → toggle fn_lock
    if (fn_active) {
        for (uint8_t row = 0; row < NUM_ROWS; row++) {
            for (uint8_t col = 0; col < NUM_COLS; col++) {
                if (debState[row][col] && !prevState[row][col]) {
                    const KeyEntry &ke = keymap[row][col];
                    if (ke.type == 1 && ke.code == HID_RAW_ESC) {
                        fn_lock   = !fn_lock;
                        fn_active = fn_lock ^ physical_fn;
                        need_rebuild = true;
                        Serial.printf("[FN] Lock %s\n", fn_lock ? "ON" : "OFF");
                    }
                }
            }
        }
    }

    // Step 2: decide rebuild vs delta
    if (!need_rebuild) {
        for (uint8_t row = 0; row < NUM_ROWS && !need_rebuild; row++) {
            for (uint8_t col = 0; col < NUM_COLS && !need_rebuild; col++) {
                if (debState[row][col] == prevState[row][col]) continue;
                const KeyEntry &ke = keymap[row][col];
                if (ke.type == KEY_TYPE_FN) {
                    need_rebuild = true;
                } else if (fn_active && ke.type == 1 && findFnRemap(ke.code)) {
                    need_rebuild = true;
                }
            }
        }
    }

    if (need_rebuild) {
        // FN layer thay đổi: rebuild toàn bộ report để đảm bảo mapping đúng
        rebuildReport(fn_active);
    } else {
        // Typing bình thường: chỉ press phím vừa nhấn, release phím vừa nhả
        // KHÔNG gọi releaseAll() → tránh intermediate empty report → tránh spam
        for (uint8_t row = 0; row < NUM_ROWS; row++) {
            for (uint8_t col = 0; col < NUM_COLS; col++) {
                if (debState[row][col] == prevState[row][col]) continue;
                const KeyEntry &ke = keymap[row][col];
                if (ke.type == 0 || ke.type == KEY_TYPE_FN) continue;
                if (ke.type == 1) {
                    if (debState[row][col]) Keyboard.pressRaw(ke.code);
                    else                    Keyboard.releaseRaw(ke.code);
                }
            }
        }
    }

    memcpy(prevState, debState, sizeof(debState));
}

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n=== ESP32-S3 HID Keyboard 17x6 ===");
    Serial.printf("Reset reason: %d\n", esp_reset_reason());

    for (uint8_t i = 0; i < NUM_ROWS; i++) {
        pinMode(ROW_PINS[i], OUTPUT);
        digitalWrite(ROW_PINS[i], HIGH);
    }
    Serial.println("Rows OK");

    for (uint8_t i = 0; i < NUM_COLS; i++) {
        pinMode(COL_PINS[i], INPUT_PULLUP);
    }
    Serial.println("Cols OK");

    Keyboard.begin();
    ConsumerControl.begin();
    USB.begin();
    Serial.println("USB HID OK");
    delay(500);
    Serial.println("Ready.");
}

static bool prevUsbReady = false;

void loop() {
    scanMatrix();

    bool usbReady = tud_hid_ready();
    if (usbReady != prevUsbReady) {
        prevUsbReady = usbReady;
        if (usbReady) {
            Serial.println(">>> USB HID CONNECTED");
            Keyboard.releaseAll();
            ConsumerControl.release();
            memset(prevState, 0, sizeof(prevState));
        } else {
            Serial.println(">>> USB HID DISCONNECTED");
            fn_lock = false;
        }
    }

    updateHID();
    delay(1);
}