/**
 * ============================================================
 *  ESP32-S3 N16R8 — USB HID Keyboard  (17 Columns × 6 Rows)
 *  Framework  : Arduino (pioarduino / ESP-IDF v5)
 *  USB Driver : Native USB → TinyUSB  (ARDUINO_USB_MODE=0)
 *  memory_type: qio_qspi  ← bắt buộc để tránh xung đột GPIO 33-37
 *  Layout     : US ANSI TKL ~87 phím
 * ============================================================
 *
 *  ┌─ WIRING ──────────────────────────────────────────────────┐
 *  │  ROW pins → OUTPUT, idle HIGH, kéo LOW từng cái để scan  │
 *  │    Row0=GPIO39  Row1=GPIO20  Row2=GPIO35                  │
 *  │    Row3=GPIO36  Row4=GPIO37  Row5=GPIO38                  │
 *  │                                                           │
 *  │  COL pins → INPUT_PULLUP  (LOW = phím đang nhấn)         │
 *  │    C0 =GPIO14  C1 =GPIO13  C2 =GPIO12  C3 =GPIO11        │
 *  │    C4 =GPIO10  C5 =GPIO9   C6 =GPIO8   C7 =GPIO7         │
 *  │    C8 =GPIO6   C9 =GPIO5   C10=GPIO4   C11=GPIO15        │
 *  │    C12=GPIO16  C13=GPIO17  C14=GPIO18  C15=GPIO40        │
 *  │    C16=GPIO41                                             │
 *  └───────────────────────────────────────────────────────────┘
 *
 *  ┌─ KEYMAP  (Row × Col) ─────────────────────────────────────┐
 *  │  Row 0: ESC 1  2  3  4  5  6  7  8  9  0  -  = BKSP ···  │
 *  │  Row 1: TAB Q  W  E  R  T  Y  U  I  O  P  [  ]  \   ···  │
 *  │  Row 2: CAP A  S  D  F  G  H  J  K  L  ;  '  ·  RET ···  │
 *  │  Row 3: LSH Z  X  C  V  B  N  M  ,  .  /  RSH UP  ······  │
 *  │  Row 4: LCT LGUI LAL ───SPC───  RAL RCT ← ↓ →  ········  │
 *  │  Row 5: F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12 PRT SC PA │
 *  └───────────────────────────────────────────────────────────┘
 *
 *  Debug Serial: GPIO43=TX, GPIO44=RX (UART0 hardware)
 *  USB-C port: xuất hiện là HID Keyboard trên Windows/Mac/Linux
 * ============================================================
 */

#include <Arduino.h>
#include <USB.h>
#include <USBHIDKeyboard.h>

// TinyUSB: kiểm tra HID interface có sẵn sàng không (device đã được host enumerate)
extern "C" bool tud_hid_ready(void);

// ─────────────────────────────────────────────────────────────────────────────
//  Hardware layout
// ─────────────────────────────────────────────────────────────────────────────
static constexpr uint8_t NUM_ROWS = 6;
static constexpr uint8_t NUM_COLS = 17;

static const uint8_t ROW_PINS[NUM_ROWS] = {39, 20, 35, 36, 37, 38};
static const uint8_t COL_PINS[NUM_COLS] = {14, 13, 12, 11, 10,  9,  8,
                                             7,  6,  5,  4, 15, 16, 17,
                                            18, 40, 41};

// ─────────────────────────────────────────────────────────────────────────────
//  HID raw usage IDs (Keyboard/Keypad page 0x07)
//  Modifier keys = 0xE0–0xE7
// ─────────────────────────────────────────────────────────────────────────────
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

// ─────────────────────────────────────────────────────────────────────────────
//  Key descriptor
//  type 0 = ô trống
//  type 1 = pressRaw() với HID usage ID (modifier hoặc special key)
//  type 2 = press(char) cho ASCII in được
// ─────────────────────────────────────────────────────────────────────────────
struct KeyEntry {
    uint8_t type;
    uint8_t code;
};

#define K_NONE      {0, 0}
#define K_RAW(c)    {1, (c)}
#define K_ASCII(c)  {2, (uint8_t)(c)}

// ─────────────────────────────────────────────────────────────────────────────
//  Keymap  [NUM_ROWS][NUM_COLS]
// ─────────────────────────────────────────────────────────────────────────────
static const KeyEntry keymap[NUM_ROWS][NUM_COLS] = {

  // Row 0: ESC  F1  F2  F3  F4  F5  F6  F7  F8  F9  F10  F11  F12  PRT  SCL  PA  ·
  { K_RAW(HID_RAW_ESC),
    K_RAW(HID_RAW_F1),  K_RAW(HID_RAW_F2),  K_RAW(HID_RAW_F3),  K_RAW(HID_RAW_F4),
    K_RAW(HID_RAW_F5),  K_RAW(HID_RAW_F6),  K_RAW(HID_RAW_F7),  K_RAW(HID_RAW_F8),
    K_RAW(HID_RAW_F9),  K_RAW(HID_RAW_F10), K_RAW(HID_RAW_F11), K_RAW(HID_RAW_F12),
    K_RAW(HID_RAW_PRTSC), K_RAW(HID_RAW_SCRLK), K_RAW(HID_RAW_PAUSE),
    K_NONE },

  // Row 1: `~  1  2  3  4  5  6  7  8  9  0  -  =  BKSP  ·  ·  ·
  { K_ASCII('`'),
    K_ASCII('1'), K_ASCII('2'), K_ASCII('3'), K_ASCII('4'), K_ASCII('5'),
    K_ASCII('6'), K_ASCII('7'), K_ASCII('8'), K_ASCII('9'), K_ASCII('0'),
    K_ASCII('-'), K_ASCII('='),
    K_RAW(HID_RAW_BKSP),
    K_NONE, K_NONE, K_NONE },

  // Row 2: TAB  Q  W  E  R  T  Y  U  I  O  P  [  ]  \  ·  ·  ·
  { K_RAW(HID_RAW_TAB),
    K_ASCII('q'), K_ASCII('w'), K_ASCII('e'), K_ASCII('r'), K_ASCII('t'),
    K_ASCII('y'), K_ASCII('u'), K_ASCII('i'), K_ASCII('o'), K_ASCII('p'),
    K_ASCII('['), K_ASCII(']'), K_ASCII('\\'),
    K_NONE, K_NONE, K_NONE },

  // Row 3: CAPS  A  S  D  F  G  H  J  K  L  ;  '  ·  ENTER  ·  ·  ·
  { K_RAW(HID_RAW_CAPS),
    K_ASCII('a'), K_ASCII('s'), K_ASCII('d'), K_ASCII('f'), K_ASCII('g'),
    K_ASCII('h'), K_ASCII('j'), K_ASCII('k'), K_ASCII('l'),
    K_ASCII(';'), K_ASCII('\''),
    K_NONE,
    K_RAW(HID_RAW_ENTER),
    K_NONE, K_NONE, K_NONE },

  // Row 4: LSFT  Z  X  C  V  B  N  M  ,  .  /  RSFT  UP  ·  ·  ·  ·
  { K_RAW(HID_RAW_LSHIFT),
    K_ASCII('z'), K_ASCII('x'), K_ASCII('c'), K_ASCII('v'), K_ASCII('b'),
    K_ASCII('n'), K_ASCII('m'),
    K_ASCII(','), K_ASCII('.'), K_ASCII('/'),
    K_RAW(HID_RAW_RSHIFT),
    K_RAW(HID_RAW_UP),
    K_NONE, K_NONE, K_NONE, K_NONE },

  // Row 5: LCTL  LGUI  LALT  ─SPC─  RALT  RCTL  ←  ↓  →  ·  ·  ·  ·
  { K_RAW(HID_RAW_LCTRL), K_RAW(HID_RAW_LGUI), K_RAW(HID_RAW_LALT),
    K_RAW(HID_RAW_SPACE), K_RAW(HID_RAW_SPACE), K_RAW(HID_RAW_SPACE),
    K_RAW(HID_RAW_SPACE), K_RAW(HID_RAW_SPACE),
    K_RAW(HID_RAW_RALT), K_RAW(HID_RAW_RCTRL),
    K_RAW(HID_RAW_LEFT), K_RAW(HID_RAW_DOWN), K_RAW(HID_RAW_RIGHT),
    K_NONE, K_NONE, K_NONE, K_NONE },
};

// ─────────────────────────────────────────────────────────────────────────────
//  Runtime state
// ─────────────────────────────────────────────────────────────────────────────
static uint8_t  rawRead  [NUM_ROWS][NUM_COLS] = {};   // raw GPIO value
static uint8_t  debState [NUM_ROWS][NUM_COLS] = {};   // debounced state
static uint8_t  prevState[NUM_ROWS][NUM_COLS] = {};   // previous debounced
static uint32_t debTimer [NUM_ROWS][NUM_COLS] = {};   // debounce timestamp

static constexpr uint16_t DEBOUNCE_MS = 20;

// ─────────────────────────────────────────────────────────────────────────────
//  HID object
// ─────────────────────────────────────────────────────────────────────────────
USBHIDKeyboard Keyboard;

// ─────────────────────────────────────────────────────────────────────────────
//  Matrix scan với debounce per-cell
// ─────────────────────────────────────────────────────────────────────────────
static void scanMatrix() {
    uint32_t now = millis();

    for (uint8_t row = 0; row < NUM_ROWS; row++) {
        digitalWrite(ROW_PINS[row], LOW);   // kích hoạt hàng
        delayMicroseconds(10);

        for (uint8_t col = 0; col < NUM_COLS; col++) {
            uint8_t raw = !digitalRead(COL_PINS[col]);  // active-LOW → đảo

            if (raw != rawRead[row][col]) {
                rawRead[row][col]  = raw;
                debTimer[row][col] = now;   // reset timer khi có cạnh
            }
            if ((now - debTimer[row][col]) >= DEBOUNCE_MS) {
                debState[row][col] = rawRead[row][col];
            }
        }

        digitalWrite(ROW_PINS[row], HIGH);  // nhả hàng
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Cập nhật HID report khi state thay đổi
//  - Modifier keys (0xE0-0xE7) dùng pressRaw() → vào modifier byte
//  - ASCII chars dùng press(char)
//  - Special keys dùng pressRaw() → vào key array (max 6-KRO)
// ─────────────────────────────────────────────────────────────────────────────
static void updateHID() {
    bool changed = (memcmp(debState, prevState, sizeof(debState)) != 0);
    if (!changed) return;

    // Debug log những phím vừa thay đổi
    for (uint8_t r = 0; r < NUM_ROWS; r++) {
        for (uint8_t c = 0; c < NUM_COLS; c++) {
            if (debState[r][c] != prevState[r][c]) {
                const KeyEntry &ke = keymap[r][c];
                Serial.printf("[%s] R%u C%u  type=%u code=0x%02X\n",
                    debState[r][c] ? "DN" : "UP", r, c, ke.type, ke.code);
            }
        }
    }

    // Nếu USB HID chưa được host enumerate → lưu state nhưng KHÔNG gửi
    // (prevState vẫn cập nhật để tránh event bị lặp)
    if (!tud_hid_ready()) {
        memcpy(prevState, debState, sizeof(debState));
        return;
    }

    // Gửi HID report: release all → re-press tất cả phím đang held
    Keyboard.releaseAll();
    uint8_t keyCount = 0;

    for (uint8_t row = 0; row < NUM_ROWS; row++) {
        for (uint8_t col = 0; col < NUM_COLS; col++) {
            if (!debState[row][col]) continue;

            const KeyEntry &ke = keymap[row][col];
            if (ke.type == 0) continue;

            if (ke.type == 1) {
                bool isMod = (ke.code >= HID_RAW_LCTRL && ke.code <= HID_RAW_RGUI);
                if (isMod || keyCount < 6) {
                    Keyboard.pressRaw(ke.code);
                    if (!isMod) keyCount++;
                }
            } else if (ke.type == 2 && keyCount < 6) {
                Keyboard.press((char)ke.code);
                keyCount++;
            }
        }
    }

    memcpy(prevState, debState, sizeof(debState));
}

// ─────────────────────────────────────────────────────────────────────────────
//  SETUP
// ─────────────────────────────────────────────────────────────────────────────
void setup() {
    // Debug UART0 (GPIO43=TX, GPIO44=RX) — cần USB-TTL adapter riêng
    Serial.begin(115200);
    delay(100);
    Serial.println("\n=== ESP32-S3 HID Keyboard 17x6 ===");
    Serial.printf("Reset reason: %d\n", esp_reset_reason());

    // ROW: push-pull output, idle HIGH
    for (uint8_t i = 0; i < NUM_ROWS; i++) {
        pinMode(ROW_PINS[i], OUTPUT);
        digitalWrite(ROW_PINS[i], HIGH);
    }
    Serial.println("Rows OK");

    // COL: input với internal pull-up
    for (uint8_t i = 0; i < NUM_COLS; i++) {
        pinMode(COL_PINS[i], INPUT_PULLUP);
    }
    Serial.println("Cols OK");

    // Khởi động USB HID
    Keyboard.begin();
    USB.begin();
    Serial.println("USB HID OK — enumerating...");
    delay(500);
    Serial.println("Ready! Keyboard active.");
}

// ─────────────────────────────────────────────────────────────────────────────
//  LOOP  (~1 kHz scan)
// ─────────────────────────────────────────────────────────────────────────────
static bool prevUsbReady = false;

void loop() {
    scanMatrix();

    // Phát hiện USB connect/disconnect và log trạng thái
    bool usbReady = tud_hid_ready();
    if (usbReady != prevUsbReady) {
        prevUsbReady = usbReady;
        if (usbReady) {
            Serial.println(">>> USB HID CONNECTED — keyboard active!");
            // Force sync: gửi ngay state hiện tại (phòng trường hợp phím đang held)
            Keyboard.releaseAll();
            memset(prevState, 0xFF, sizeof(prevState));  // force "changed" on next scan
        } else {
            Serial.println(">>> USB HID DISCONNECTED");
        }
    }

    updateHID();
    delay(1);
}