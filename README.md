# ESP32 87-Key Hand-Wired Mechanical Keyboard

A custom, DIY 87-key (Tenkeyless Layout) mechanical keyboard powered by the ESP32-S3 microcontroller. This project utilizes a traditional hand-wired matrix approach housed within a sleek, layered acrylic enclosure.

---

## 🚀 Features

- **Single-Mode Connectivity:** Reliable USB-wired keyboard operation powered directly via the ESP32-S3 microcontroller.
- **Hand-Wired Matrix:** Built without a traditional PCB—switches are hand-wired into a rows-and-columns matrix using diodes for anti-ghosting.
- **Triple Type-C Interfaces:** Features 3 hardware Type-C breakout ports positioned at different angles to accommodate any desk setup or cable routing preference.
- **Layered Acrylic Enclosure:** A robust, sandwich-style acrylic case that acts as both the switch plate and structural frame.
- **Cross-Platform Support:** Hardware-level function keys to switch between standard Windows/Linux and macOS layouts.
- **Media Controls:** Integrated volume adjustments and media controls via hardware function (`Fn`) combinations.

---

## 🛠️ Hardware Component Checklist

To build this keyboard, you will need the following components:

| Component | Description | Quantity |
| :--- | :--- | :--- |
| **MCU Controller** | ESP32-S3 Development Board (e.g., NodeMCU-S3 or mini variant) | 1 |
| **Case & Plate** | Custom Layered Acrylic Plates (Top, Plate, Middle layers, Bottom) | 1 Set |
| **Switches** | MX-compatible Mechanical Keyboard Switches | 87 |
| **Keycaps** | 87-key (TKL) Profile Layout Keycaps | 87 |
| **Diodes** | 1N4148 Switching Diodes (One per switch for anti-ghosting) | 87 |
| **Wiring** | Solid core or stranded wire (different colors recommended) | As needed |
| **Connectors** | Type-C Female Breakout Boards | 3 |
| **Misc** | M3 Screws and Standoffs, Stabilizers (Plate-mount recommended) | As needed |

---

## 📐 Matrix Layout & Hand-Wiring Guide

Because this project is completely hand-wired, you will need to construct the matrix manually:

1. **Switch Installation:** Pop all 87 switches into the designated acrylic switch plate layer.
2. **Diode Matrix (Rows):** Solder a 1N4148 diode to one of the pins of every single switch. Connect the other ends of the diodes together horizontally to form the **Rows**.
3. **Column Wiring:** Solder a continuous wire vertically connecting the remaining free pin of each switch to form the **Columns**.
4. **MCU Connections:** Route each row and column wire directly to the designated GPIO pins on your ESP32-S3 development board as configured in the firmware.
5. **Type-C Breakouts:** Wire your preferred internal Type-C port to the ESP32-S3's VBUS, GND, D+, and D- pins for the external connection.

---

## 💻 Firmware Setup & Flashing

The firmware is configured and uploaded using the **Arduino IDE**.

### 1. Board Manager Configuration
Open Arduino IDE, navigate to `File` > `Preferences`, and add the following URL to the **Additional Boards Manager URLs** field:
```
[https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json](https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json)
```
### 2. Dependency Libraries
Install the required keyboard/USB libraries via the Arduino Library Manager (Tools > Manage Libraries):

USBHID (Built-in ESP32-S3 USB stack) or native Keyboard library support.

3. IDE Compilation Settings
Go to Tools and configure your target settings:

Board: ESP32S3 Dev Module (or your specific S3 board variant)

USB Firmware MSC On Boot: Disabled

USB DFU On Boot: Disabled

USB-OTG CDC on Boot: Enabled (for debugging)

Upload Speed: 921600

4. Flashing
Open the keyboard_main.ino sketch, connect your ESP32-S3 to your computer via the USB-OTG port, select the correct COM Port, and click Upload.

📄 License
This project is open-source. Please check the repository's main LICENSE file for usage terms.
