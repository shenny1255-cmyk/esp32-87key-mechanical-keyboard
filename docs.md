# Tài liệu giải thích source code — ESP32-S3 HID Keyboard

---

## 1. `src/main.cpp` — Firmware chính

### Phần include & khai báo ngoài

```cpp
#include <Arduino.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDConsumerControl.h>
```
- **Arduino.h** — thư viện lõi Arduino: `millis()`, `pinMode()`, `digitalWrite()`, `digitalRead()`.
- **USB.h** — thư viện USB native của ESP32-S3, khởi động stack TinyUSB.
- **USBHIDKeyboard.h** — lớp HID Keyboard, cho phép gửi keycode/modifier đến host.
- **USBHIDConsumerControl.h** — lớp HID Consumer Control, dùng để gửi phím media (mute, volume, brightness…).

```cpp
extern "C" bool tud_hid_ready(void);
```
- Khai báo hàm từ TinyUSB để kiểm tra xem host (PC) đã enumerate keyboard chưa.
- Nếu chưa enumerate thì không gửi HID report (tránh crash/dropped report).

---

### Khai báo ma trận phần cứng

```cpp
static constexpr uint8_t NUM_ROWS = 6;
static constexpr uint8_t NUM_COLS = 17;
```
- Kích thước ma trận: 6 hàng × 17 cột = tối đa 102 phím.

```cpp
static const uint8_t ROW_PINS[NUM_ROWS] = {39, 21, 35, 36, 37, 38};
```
- GPIO cho 6 hàng (ROW). Mỗi hàng được kéo LOW luân phiên để quét.
- **Lưu ý**: Row 1 dùng GPIO21, KHÔNG dùng GPIO20 vì GPIO20 là chân USB D+ của ESP32-S3.

```cpp
static const uint8_t COL_PINS[NUM_COLS] = {14,13,12,11,10,9,8,7,6,5,4,15,16,17,18,40,41};
```
- GPIO cho 17 cột (COL). Được cấu hình INPUT\_PULLUP, đọc LOW = phím đang nhấn.

---

### HID Usage ID — Keyboard/Keypad Page (0x07)

```cpp
#define HID_RAW_LCTRL  0xE0  // Left Control
#define HID_RAW_LSHIFT 0xE1  // Left Shift
...
#define HID_RAW_RGUI   0xE7  // Right GUI (Windows/Cmd)
```
- Modifier keys nằm ở range 0xE0–0xE7. Khi gọi `pressRaw()` với các code này, bit tương ứng được set trong **modifier byte** của HID report.

```cpp
#define HID_RAW_ESC   0x29
#define HID_RAW_BKSP  0x2A   // Backspace
#define HID_RAW_TAB   0x2B
#define HID_RAW_ENTER 0x28
...
#define HID_RAW_UP    0x52
```
- Các code theo **HID Usage Tables** (USB HID spec, Keyboard/Keypad page 0x07).

```cpp
#define HID_RAW_KEY_P  0x13   // phím P (dùng cho combo Win+P)
#define HID_RAW_KEY_S  0x16   // phím S (reserved)
```
- HID keycode cho chữ cái cụ thể, dùng khi tạo keyboard shortcut (KB\_COMBO).

---

### Consumer Control HID codes (Usage Page 0x0C)

```cpp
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
```
- Mã chuẩn HID Consumer Control (USB HID spec, Usage Page 0x0C).
- Được gửi qua `ConsumerControl.press()`, KHÔNG phải qua Keyboard.
- `CC_MIC_MUTE (0xCF)` = Privacy Screen Toggle, Windows 10+ dùng để tắt mic.

---

### Struct KeyEntry

```cpp
struct KeyEntry {
    uint8_t type;
    uint8_t code;
};
```
- Mỗi ô trong ma trận keymap được mô tả bởi 2 byte:
  - `type = 0` → ô trống, bỏ qua.
  - `type = 1` → gửi `Keyboard.pressRaw(code)`.
  - `type = 3` → là phím FN, không gửi HID, kích hoạt FN layer.

```cpp
#define KEY_TYPE_FN 3
```
- Hằng số type cho phím FN.

---

### Include keymap tự sinh

```cpp
#include "keymap_generated.h"
```
- File này được tự động sinh bởi `extra_scripts/gen_keymap.py` khi build.
- Chứa mảng `keymap[NUM_ROWS][NUM_COLS]` kiểu `KeyEntry`.
- Để thay đổi layout: sửa `keymap.json` rồi chạy lại `pio run`.

---

### FN Layer

```cpp
enum class FnType : uint8_t {
    FN_LOCK_TOGGLE = 0,
    CONSUMER       = 1,
    KB_COMBO       = 2,
    NO_OP          = 3,
};
```
- Enum định nghĩa loại hành động khi FN được kích hoạt:
  - `FN_LOCK_TOGGLE` → toggle trạng thái FN Lock (ESC không gửi).
  - `CONSUMER` → gửi HID Consumer Control code (media/brightness).
  - `KB_COMBO` → gửi tổ hợp modifier + key (ví dụ: Win+Tab).
  - `NO_OP` → nuốt phím, không làm gì.

```cpp
struct FnRemap {
    uint8_t  triggerCode;
    FnType   fnType;
    uint16_t fnCode;
};
```
- Mỗi entry FN layer: trigger = HID code của phím gốc, fnType = loại hành động, fnCode = mã cần gửi.

```cpp
#define COMBO(mod, key)  ((uint16_t)((mod) << 8) | (uint8_t)(key))
```
- Macro đóng gói modifier (high byte) + keycode (low byte) thành 1 `uint16_t`.
- Ví dụ: `COMBO(0xE3, 0x2B)` = Win+Tab.

```cpp
static const FnRemap FN_LAYER[] = {
    {HID_RAW_ESC,   FnType::FN_LOCK_TOGGLE, 0},
    {HID_RAW_F1,    FnType::CONSUMER, CC_MUTE},
    ...
};
```
- Bảng tra cứu toàn bộ FN layer. Được tra bởi hàm `findFnRemap()`.

| FN + Phím | Hành động |
|-----------|-----------|
| ESC | Toggle FN Lock |
| F1 | Mute |
| F2 | Volume Down |
| F3 | Volume Up |
| F4 | Mic Mute |
| F5 | Win+Tab (Task View) |
| F6 | Win+P (Projection) |
| F7 | Browser Back |
| F8 | Browser Forward |
| F9 | Search |
| F10 | (reserved / no-op) |
| F11 | Brightness Down |
| F12 | Brightness Up |
| ← | Bài trước |
| → | Bài tiếp theo |
| ↑ | Stop |
| ↓ | Play/Pause |

```cpp
static const FnRemap* findFnRemap(uint8_t code) {
    for (const auto &r : FN_LAYER) {
        if (r.triggerCode == code) return &r;
    }
    return nullptr;
}
```
- Tìm kiếm tuyến tính trong bảng FN\_LAYER theo HID code.
- Trả về pointer đến entry tìm thấy, hoặc `nullptr` nếu không có.

---

### Runtime state (biến trạng thái)

```cpp
static uint8_t  rawRead  [NUM_ROWS][NUM_COLS] = {};
```
- Giá trị GPIO đọc ngay lập tức (trước debounce). 1 = đang nhấn, 0 = nhả.

```cpp
static uint8_t  debState [NUM_ROWS][NUM_COLS] = {};
```
- Giá trị SAU debounce — đây là trạng thái "thật" của phím.

```cpp
static uint8_t  prevState[NUM_ROWS][NUM_COLS] = {};
```
- Trạng thái debounce của lần scan trước. So sánh với `debState` để phát hiện thay đổi.

```cpp
static uint32_t debTimer [NUM_ROWS][NUM_COLS] = {};
```
- Timestamp (ms) của lần đọc raw cuối cùng có edge (thay đổi giá trị). Dùng cho debounce.

```cpp
static constexpr uint16_t DEBOUNCE_MS = 25;
```
- Thời gian debounce: phím phải ổn định 25ms liên tục mới được ghi nhận.
- 25ms: đủ lọc bounce cơ học, không bị lag ngay cả khi type nhanh.

```cpp
static bool fn_lock = false;
```
- Trạng thái FN Lock: `true` = FN layer luôn bật dù không giữ phím FN.

---

### HID objects

```cpp
USBHIDKeyboard        Keyboard;
USBHIDConsumerControl ConsumerControl;
```
- Hai interface HID riêng biệt: Keyboard và Consumer Control.
- Cả hai đều được enumerate trên cùng một USB device.

---

### Hàm `scanMatrix()`

```cpp
static void scanMatrix() {
    uint32_t now = millis();
```
- Lấy timestamp hiện tại (tính bằng ms kể từ khi boot).

```cpp
    for (uint8_t row = 0; row < NUM_ROWS; row++) {
        digitalWrite(ROW_PINS[row], LOW);
        delayMicroseconds(10);
```
- Kích hoạt hàng hiện tại bằng cách kéo xuống LOW.
- Chờ 10µs để tín hiệu ổn định trước khi đọc.

```cpp
        for (uint8_t col = 0; col < NUM_COLS; col++) {
            uint8_t raw = !digitalRead(COL_PINS[col]);
```
- Đọc từng cột. `!` để đảo: cột đọc LOW khi nhấn (active-low + pull-up) → đảo thành 1.

```cpp
            if (raw != rawRead[row][col]) {
                rawRead[row][col]  = raw;
                debTimer[row][col] = now;
            }
```
- Nếu có edge (thay đổi), cập nhật `rawRead` và reset debounce timer.

```cpp
            if ((now - debTimer[row][col]) >= DEBOUNCE_MS) {
                debState[row][col] = rawRead[row][col];
            }
```
- Chỉ cập nhật `debState` khi giá trị raw đã ổn định đủ DEBOUNCE\_MS ms.

```cpp
        digitalWrite(ROW_PINS[row], HIGH);
```
- Nhả hàng về HIGH (inactive) trước khi chuyển sang hàng tiếp theo.

---

### Hàm `updateHID()`

```cpp
bool changed = (memcmp(debState, prevState, sizeof(debState)) != 0);
if (!changed) return;
```
- So sánh toàn bộ ma trận với lần trước. Nếu không có gì thay đổi, thoát ngay (tiết kiệm CPU).

```cpp
for (uint8_t r = 0; r < NUM_ROWS; r++) {
    for (uint8_t c = 0; c < NUM_COLS; c++) {
        if (debState[r][c] != prevState[r][c]) {
            Serial.printf("[%s] R%u C%u type=%u code=0x%02X\n", ...);
```
- Debug log: in ra serial mỗi khi có phím thay đổi trạng thái.
- `DN` = key down (vừa nhấn), `UP` = key up (vừa nhả).

```cpp
if (!tud_hid_ready()) {
    memcpy(prevState, debState, sizeof(debState));
    return;
}
```
- Nếu host chưa enumerate (USB chưa kết nối hoàn tất), vẫn cập nhật `prevState` nhưng không gửi HID report.
- Tránh buffer overflow hoặc mất sync khi cắm/rút USB.

```cpp
bool physical_fn = false;
for (...) if (debState[row][col] && keymap[row][col].type == KEY_TYPE_FN)
    physical_fn = true;
```
- Pass 1: dò xem phím FN vật lý có đang được giữ không.

```cpp
bool fn_active = fn_lock ^ physical_fn;
```
- XOR: nếu fn\_lock ON và nhấn FN → tắt FN layer tạm thời (invert).
- Nếu fn\_lock OFF và nhấn FN → bật FN layer.
- Nếu fn\_lock ON và không nhấn FN → FN layer vẫn bật.

```cpp
if (fn_active) {
    if (debState[row][col] && !prevState[row][col]) {       // key-down event
        if (ke.type == 1 && ke.code == HID_RAW_ESC) {
            fn_lock = !fn_lock;
```
- Phát hiện FN+ESC *vừa được nhấn xuống* (transition 0→1) → toggle fn\_lock.
- Chỉ xử lý on key-down (không xử lý khi giữ hoặc nhả).

```cpp
Keyboard.releaseAll();
ConsumerControl.release();
```
- Xả toàn bộ HID report. Sau đó re-press lại tất cả phím đang held.
- Đây là phương pháp "stateless report": mỗi scan tạo lại report từ đầu.

```cpp
if (fn_active && ke.type == 1) {
    const FnRemap *remap = findFnRemap(ke.code);
    if (remap) { switch (remap->fnType) { ... } continue; }
}
```
- Với mỗi phím type=1 đang nhấn: tra bảng FN\_LAYER.
- Nếu tìm thấy → xử lý theo fnType, rồi `continue` (bỏ qua xử lý thông thường).

```cpp
case FnType::CONSUMER:
    if (!consumerCode) consumerCode = remap->fnCode;
```
- Lưu consumer code để gửi sau (chỉ 1 consumer code mỗi report).

```cpp
case FnType::KB_COMBO: {
    uint8_t mod = (remap->fnCode >> 8) & 0xFF;
    uint8_t key = remap->fnCode & 0xFF;
    Keyboard.pressRaw(mod);
    Keyboard.pressRaw(key);
```
- Tách modifier (high byte) và key (low byte) từ fnCode.
- `pressRaw(mod)` → với modifier code 0xE0-0xE7, tự động set modifier bit.
- `pressRaw(key)` → đưa keycode vào key array.

```cpp
if (ke.type == 1) {
    bool isMod = (ke.code >= HID_RAW_LCTRL && ke.code <= HID_RAW_RGUI);
    if (isMod || keyCount < 6) {
        Keyboard.pressRaw(ke.code);
        if (!isMod) keyCount++;
    }
}
```
- Gửi phím thông thường qua `pressRaw()`.
- Modifier keys (0xE0-0xE7) không đếm vào `keyCount` (không bị giới hạn 6-KRO).
- Non-modifier keys: tối đa 6 phím đồng thời (6-Key Rollover theo HID spec).

```cpp
if (consumerCode) ConsumerControl.press(consumerCode);
```
- Gửi consumer control report nếu có media key đang active.

```cpp
memcpy(prevState, debState, sizeof(debState));
```
- Cập nhật prevState để lần scan tiếp theo có baseline so sánh.

---

### Hàm `setup()`

```cpp
Serial.begin(115200);
```
- Khởi động UART0 (GPIO43=TX, GPIO44=RX) ở 115200 baud để debug.

```cpp
pinMode(ROW_PINS[i], OUTPUT); digitalWrite(ROW_PINS[i], HIGH);
```
- Cấu hình hàng: OUTPUT, idle HIGH (active-low scan).

```cpp
pinMode(COL_PINS[i], INPUT_PULLUP);
```
- Cấu hình cột: INPUT với pull-up nội. LOW = phím đang nhấn.

```cpp
Keyboard.begin(); ConsumerControl.begin(); USB.begin();
```
- Khởi động cả 2 HID interface, sau đó bắt đầu USB stack.

---

### Hàm `loop()`

```cpp
scanMatrix();
```
- Quét toàn bộ ma trận phím, cập nhật debState.

```cpp
bool usbReady = tud_hid_ready();
if (usbReady != prevUsbReady) {
    ...
    memset(prevState, 0xFF, sizeof(prevState));
}
```
- Phát hiện USB connect/disconnect.
- Khi USB vừa connect: set `prevState` toàn 0xFF để buộc `updateHID()` xử lý lại toàn bộ state.

```cpp
updateHID(); delay(1);
```
- Cập nhật HID report nếu có thay đổi.
- `delay(1)` → tần suất scan ~1000 Hz (1 ms/cycle).

---

## 2. `extra_scripts/gen_keymap.py` — Bộ sinh keymap tự động

### Tổng quan

Script này chạy **tự động mỗi lần build** (PlatformIO pre-script).  
Đọc `keymap.json` → sinh `src/keymap_generated.h`.

---

### `HID_TABLE` — Bảng tra HID code

```python
**{c: ("raw", 0x04 + ord(c) - ord('a')) for c in "abcde...z"},
```
- a → 0x04, b → 0x05, ..., z → 0x1D  (HID Keyboard Usage Table, letters).

```python
**{str(d): ("raw", 0x1E + d - 1) for d in range(1, 10)},
"0": ("raw", 0x27),
```
- 1 → 0x1E, 2 → 0x1F, ..., 9 → 0x26, 0 → 0x27.

```python
"`": ("raw", 0x35),  "-": ("raw", 0x2D),  "=": ("raw", 0x2E),
"[": ("raw", 0x2F),  "]": ("raw", 0x30),  "\\": ("raw", 0x31),
";": ("raw", 0x33),  "'": ("raw", 0x34),  ",": ("raw", 0x36),
".": ("raw", 0x37),  "/": ("raw", 0x38),  " ": ("raw", 0x2C),
```
- Ký tự đặc biệt → vị trí phím vật lý (unshifted).
- Shift + phím được tạo bởi HOST khi modifier SHIFT được set, không cần định nghĩa riêng.

```python
"FN": ("fn", 0x00),
```
- Phím FN → type=3. Firmware xử lý đặc biệt, không gửi HID.

---

### Hàm `key_to_entry(key)`

```python
ktype, code = HID_TABLE[k]
if ktype == "none":   return "{0, 0}"
elif ktype == "fn":   return "{3, 0x00}"
else:                 return f"{{1, 0x{code:02X}}}"
```
- Chuyển tên phím từ JSON → C++ struct literal `{type, code}`.
- Tất cả keys đều là type=1 (raw HID code), trừ NONE (0) và FN (3).
- **Lý do bỏ type=2**: `Keyboard.press(char)` có thể ghi đè modifier byte, làm Shift+letter không ra chữ hoa. Dùng `pressRaw()` với HID code thật cho kết quả đúng.

---

### Hàm `generate(json_path, out_path)`

```python
rows = km["rows"]; cols = km["cols"]; keymap = km["keymap"]
```
- Đọc kích thước ma trận và dữ liệu keymap từ JSON.

```python
while len(row_keys) < cols: row_keys.append("NONE")
row_keys = row_keys[:cols]
```
- Pad/trim mỗi hàng về đúng `cols` phần tử. Hàng thiếu phím sẽ tự thêm NONE.

```python
entries = [key_to_entry(k) for k in row_keys]
lines.append("  { " + ", ".join(entries) + " },")
```
- Sinh từng hàng của mảng C++.

---

### `_run()` và PlatformIO integration

```python
if __name__ == "__main__": _run()
else:
    try: Import("env"); _run()
    except Exception: pass
```
- Chạy độc lập: `python extra_scripts/gen_keymap.py`
- Chạy qua PlatformIO: tự động gọi trước mỗi lần build nhờ `extra_scripts = pre:...` trong `platformio.ini`.

---

## 3. `keymap.json` — Định nghĩa layout

```json
{
  "name": "...",
  "rows": 6,
  "cols": 17,
  "keymap": [
    ["ESC", "F1", "F2", ...],
    ["`",   "1",  "2",  ...],
    ...
  ]
}
```
- Đây là file duy nhất cần chỉnh sửa khi thay đổi layout.
- Mỗi chuỗi trong mảng là tên phím được tra trong `HID_TABLE`.
- `NONE` = ô trống (phím không dùng hoặc phím vật lý rộng).
- `FN` = phím FN tùy chỉnh.

---

## 4. Sơ đồ luồng hoạt động

```
loop() mỗi 1ms
    │
    ├─ scanMatrix()
    │      Kéo từng ROW xuống LOW → đọc 17 COL
    │      Debounce 25ms per cell → cập nhật debState
    │
    └─ updateHID()
           │
           ├─ So sánh debState vs prevState → không đổi → return
           │
           ├─ Debug log qua Serial
           │
           ├─ tud_hid_ready()? → Không → lưu state, return
           │
           ├─ Detect physical FN
           ├─ fn_active = fn_lock XOR physical_fn
           │
           ├─ [FN+ESC down?] → toggle fn_lock
           │
           ├─ releaseAll() + ConsumerControl.release()
           │
           ├─ Duyệt từng ô đang nhấn:
           │      ├─ type=0, type=3 → bỏ qua
           │      ├─ fn_active + type=1 + in FN_LAYER?
           │      │      ├─ FN_LOCK → không gửi
           │      │      ├─ CONSUMER → lưu consumer code
           │      │      ├─ KB_COMBO → pressRaw(mod) + pressRaw(key)
           │      │      └─ NO_OP → bỏ qua
           │      └─ type=1 bình thường → pressRaw(code)
           │
           ├─ ConsumerControl.press(consumerCode) nếu có
           │
           └─ memcpy prevState = debState
```

---

## 5. Thông tin GPIO quan trọng

| Pin | GPIO | Chức năng |
|-----|------|-----------|
| Row 0 | 39 | Hàng ESC/F-keys |
| Row 1 | **21** | Hàng `~1-BKSP` (21 thay vì 20 vì GPIO20 = USB D+) |
| Row 2 | 35 | Hàng TAB/QWERTY |
| Row 3 | 36 | Hàng CAPS/ASDF |
| Row 4 | 37 | Hàng SHIFT/ZXCV |
| Row 5 | 38 | Hàng CTRL/SPACE |
| UART TX | 43 | Debug Serial (9600/115200) |
| UART RX | 44 | Debug Serial |

> **GPIO20 không được dùng** cho row/col vì trên ESP32-S3 nó là chân USB D+. Dùng GPIO20 sẽ làm đứt kết nối USB.

---

## 6. Cách thêm/sửa layout

1. Mở `keymap.json`
2. Sửa tên phím trong mảng `"keymap"` (dùng tên trong `HID_TABLE`)
3. Chạy `pio run --target upload` — script tự sinh lại `keymap_generated.h` trước khi compile

## 7. Cách thêm FN combo mới

1. Mở `src/main.cpp`
2. Thêm entry vào mảng `FN_LAYER[]`:
   ```cpp
   {HID_RAW_F10, FnType::KB_COMBO, COMBO(HID_RAW_LGUI, 0x16)},  // Win+S
   ```
3. Build và upload.
