# MR. ARES — Personal Desk Companion

<p align="center">
  <img src="images/prototype.png" alt="MR. ARES ESP32 desk companion prototype" width="650">
</p>

<p align="center">
  <b>An ESP32-powered personal desk companion with a TFT interface and Android companion app.</b>
</p>

<p align="center">
  <a href="https://github.com/Abishek040/Mr-ARES/releases/download/v1.0.0/Mr.ARES.apk">Download Android App</a>
</p>

---

## 1. About the Project

**MR. ARES** is a smart desk companion built around an ESP32 microcontroller. It combines a colour TFT display, physical navigation buttons, Wi-Fi connectivity, a buzzer-based alert system, and an Android companion application.

The ESP32 runs the device interface and a local HTTP API. The Android app pairs with the device and provides a convenient way to manage notifications, events and device settings.

The project is designed as a buildable hardware/software reference. This repository provides the ESP32 firmware, circuit reference, prototype and interface images, and the Android APK. The Flutter application source code is not included.

### Main features

- Animated home screen with clock, date, day/night visuals and daily thought.
- TFT menu with Notifications, Event Countdown, Calendar and About sections.
- Six-button physical navigation.
- Wi-Fi connection with automatic reconnection.
- QR/PIN-based pairing with the Android companion app.
- Notification forwarding to the desk display, with read and delete actions.
- Incoming call information and a repeated buzzer alert.
- Event storage, calendar view and event reminders.
- Persistent device settings and pairing information using ESP32 Preferences.
- mDNS device discovery using `ares.local` on supported networks.
- Non-blocking buzzer patterns for user-interface and system feedback.

## 2. Project Gallery

The project gallery is organized into separate sections for the physical prototype, device display, Android application and hardware connections. All images are available in the `images/` directory.

### 2.1 Physical Prototype

<p align="center">
  <img src="images/prototype.png" alt="MR. ARES physical ESP32 desk companion prototype" width="750">
</p>

### 2.2 Device UI

<p align="center">
  <img src="images/screen.png" alt="MR. ARES TFT display interface showing the About menu, main menu, calendar and home screen" width="900">
</p>

### 2.3 App Interface

<p align="center">
  <img src="images/app.png" alt="MR. ARES Android companion application showing Home, Connect, Events and About screens" width="750">
</p>

### 2.4 Hardware Connections

<p align="center">
  <img src="images/circuit.jpeg" alt="MR. ARES ESP32, TFT display, buttons and buzzer circuit connection reference" width="750">
</p>

## 3. Hardware Required

The following is the hardware used by the firmware and prototype.

| No. | Component | Quantity | Purpose |
|---:|---|---:|---|
| 1 | ESP32 DevKit V1 | 1 | Main controller, Wi-Fi and HTTP server |
| 2 | 1.8-inch ST7735 TFT display, 128 × 160 | 1 | Device user interface |
| 3 | Momentary push buttons | 6 | UP, DOWN, LEFT, RIGHT, OK and BACK |
| 4 | Active buzzer, compatible with the selected supply | 1 | Notification, call and system sounds |
| 5 | BC547 NPN transistor | 1 | Buzzer low-side driver |
| 6 | 1 kΩ resistor | 1 | Transistor base current limiting |
| 7 | 10 kΩ resistor | 1 | Transistor base pull-down |
| 8 | Breadboard or perfboard | 1 | Prototype assembly |
| 9 | Jumper wires | As required | Connections |
| 10 | Regulated USB 5 V supply / USB cable | 1 | ESP32 power |

**Important:** The TFT breakout-board supply requirements vary by module. Check the markings and documentation for your exact display board. Use 3.3 V logic with the ESP32. Do not connect a 5 V logic signal to an ESP32 GPIO.

## 4. Circuit and Pin Connections

Use `images/circuit.jpeg` as the visual circuit reference. The pin assignments below are taken from the published firmware configuration.

### ESP32 pin mapping

| ESP32 GPIO | Connected component | Signal |
|---:|---|---|
| GPIO 15 | TFT | CS |
| GPIO 4 | TFT | DC / A0 |
| GPIO 2 | TFT | RESET |
| GPIO 1 | TFT | MOSI / SDA |
| GPIO 3 | TFT | SCLK / SCK |
| GPIO 5 | Push button 1 | UP |
| GPIO 18 | Push button 2 | DOWN |
| GPIO 19 | Push button 3 | LEFT |
| GPIO 21 | Push button 4 | RIGHT |
| GPIO 22 | Push button 5 | OK |
| GPIO 23 | Push button 6 | BACK |
| GPIO 17 | BC547 base through 1 kΩ | Buzzer control |

### TFT display connections

| TFT pin | ESP32 connection |
|---|---|
| VCC | Supply required by your exact TFT breakout (3.3 V is the safe logic reference) |
| GND | GND |
| SCL / SCK | GPIO 3 |
| SDA / MOSI | GPIO 1 |
| RES / RESET | GPIO 2 |
| DC / A0 | GPIO 4 |
| CS | GPIO 15 |
| LED / BL | Backlight supply required by the module |

Some ST7735 boards label MOSI as `SDA` and SCLK as `SCL`. These are SPI signals, not I²C signals.

### Navigation buttons

Each button is connected between its assigned GPIO and GND. The firmware configures the button pins as `INPUT_PULLUP`, so an external pull-up resistor is not normally required.

| Button | GPIO |
|---|---:|
| UP | 5 |
| DOWN | 18 |
| LEFT | 19 |
| RIGHT | 21 |
| OK | 22 |
| BACK | 23 |

### Buzzer driver (BC547)

Use the NPN transistor as a low-side switch:

1. ESP32 GPIO 17 → 1 kΩ resistor → BC547 base.
2. 10 kΩ resistor → between BC547 base and GND.
3. BC547 emitter → GND.
4. BC547 collector → buzzer negative terminal.
5. Buzzer positive terminal → suitable regulated positive supply.
6. ESP32 GND and buzzer-supply GND must be common.

Check the pinout of your particular BC547 package before wiring; do not assume the lead order without checking its datasheet. Confirm that the buzzer's rated voltage and current are suitable for the supply and transistor. If the buzzer is magnetic/inductive, use suitable flyback protection.

### Important GPIO1 / GPIO3 note

This firmware assigns GPIO 1 and GPIO 3 to the TFT SPI MOSI and SCLK signals. On many ESP32 DevKit boards these pins are also UART0 TX/RX, which are used for USB serial upload and serial monitoring. This can cause upload or serial-debugging conflicts depending on the board and wiring.

The pin mapping is documented as it exists in this firmware. If you change these pins, update the firmware's `TFT_MOSI`, `TFT_SCLK` definitions and `SPI.begin(...)` call together, then test the display and upload process. Do not move wires without updating the code.

## 5. Firmware Requirements

### Software

- Arduino IDE 2.x (recommended), or a compatible Arduino CLI workflow.
- Espressif ESP32 Arduino board package.
- USB data cable suitable for your ESP32 DevKit.
- The libraries listed below.

### Required Arduino libraries

Install these using **Arduino IDE → Sketch → Include Library → Manage Libraries**.

| Library Manager search name | Header used by firmware | Purpose |
|---|---|---|
| Adafruit GFX Library | `Adafruit_GFX.h` | Graphics drawing primitives |
| Adafruit ST7735 and ST7789 Library | `Adafruit_ST7735.h` | ST7735 TFT driver |
| ArduinoJson (7.x) | `ArduinoJson.h` | JSON parsing and API responses |
| QRCode library (ricmoo) | `qrcode.h` | QR code generation |

The TFT libraries may install required dependencies such as Adafruit BusIO automatically. Allow the Library Manager to install dependencies when prompted.

The following headers are provided by the ESP32 Arduino core or standard C/C++ environment; do not install separate libraries for them:

- `SPI.h`
- `WiFi.h`
- `WebServer.h`
- `ESPmDNS.h`
- `Preferences.h`
- `time.h`
- `sys/time.h`
- `math.h`
- `esp_sntp.h`

**Version note:** The firmware uses the ArduinoJson 7 `JsonDocument` API. Install a compatible ArduinoJson 7 release rather than an older 6.x release.

## 6. Install the ESP32 Board Package

1. Open Arduino IDE.
2. Open **File → Preferences**.
3. Add the Espressif package index URL to **Additional boards manager URLs**:

   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`

4. Open **Tools → Board → Boards Manager**.
5. Search for **esp32**.
6. Install **esp32 by Espressif Systems**.
7. Select **Tools → Board → ESP32 Arduino → ESP32 Dev Module** (or the exact board profile matching your ESP32 DevKit).

Refer to the official [Arduino-ESP32 documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/).

## 7. Configure the Firmware

Open `ARES_firmware.ino` and edit the configuration near the top of the file before compiling.

```cpp
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* TZ_INFO   = "UTC0";
const char* DEVICE_HOST = "ares";
```

Replace:

- `YOUR_WIFI_NAME` with the 2.4 GHz Wi-Fi network name.
- `YOUR_WIFI_PASSWORD` with that network's password.
- `UTC0` with your local POSIX timezone string.

For India Standard Time, use:

```cpp
const char* TZ_INFO = "IST-5:30";
```

The ESP32 connects to the configured Wi-Fi network in station mode. The phone running the MR. ARES app should be able to reach the ESP32 over the same local network. Guest Wi-Fi networks or router client-isolation settings may prevent devices from communicating.

### Keep credentials private

Do not commit your personal Wi-Fi name or password to a public repository. Before publishing, restore the placeholders in the public firmware. For your own device, enter the real credentials locally. If you have already committed real credentials, remove them from the repository history and change the Wi-Fi password.

Other project identity and app information (developer name, contact details, website, repository URL and APK URL) can be edited in the firmware's configuration constants if you fork the project.

## 8. Upload Firmware to the ESP32

1. Download or clone this repository.
2. Install the ESP32 board package and required libraries.
3. Open `ARES_firmware.ino` in Arduino IDE.
4. Enter your Wi-Fi credentials and timezone locally.
5. Connect the ESP32 using a USB data cable.
6. Select the ESP32 board and the correct serial port from **Tools**.
7. Select **Sketch → Verify/Compile**.
8. If compilation succeeds, select **Sketch → Upload**.
9. Wait for the upload to finish, then reset the ESP32 if required.

If the upload fails, disconnect peripherals from UART0 pins while uploading, check the selected port and board, and retry. The current firmware uses GPIO1 and GPIO3 for TFT SPI, so this wiring may interfere with serial upload on some DevKit boards.

## 9. First-Time Device Setup

1. Power the ESP32.
2. The TFT starts the ARES interface.
3. The device attempts to connect to the Wi-Fi credentials configured in the firmware.
4. When Wi-Fi is connected, the device starts its local HTTP service and mDNS service.
5. Open the Android MR. ARES companion app.
6. Navigate to **Connect**.
7. On the device, open the pairing / QR option from the connection screen.
8. Display the pairing QR/PIN and scan it using the app.
9. Once pairing succeeds, the device and app can exchange authenticated requests.

The device hostname is configured as `ares`. On networks that support mDNS, the device may be reachable at:

`http://ares.local`

If mDNS is unavailable, use the ESP32's IP address shown by your router or network tools. The phone and ESP32 must be on a network that permits local device-to-device traffic.

## 10. Android Companion Application

The Android APK is provided as a release asset. The Flutter application source code is not included in this repository.

**[Download MR. ARES Android APK (v1.0.0)](https://github.com/Abishek040/Mr-ARES/releases/download/v1.0.0/Mr.ARES.apk)**

Installation:

1. Download the APK using the link above.
2. Open the downloaded APK on your Android phone.
3. If Android asks, allow installation from that source.
4. Complete installation and open MR. ARES.
5. Connect the phone and ESP32 to the same Wi-Fi network.
6. Pair using the QR/PIN flow described above.

Only install APK files from a release you trust. Android may show a warning because the APK is distributed outside the Play Store.

### App functions

- Home: device connection overview and quick access.
- Connect: QR pairing or manual IP/PIN connection.
- Events: create and manage reminders/events.
- About: application and developer information.

The app can send notifications and incoming caller information to the ESP32 when the required Android permissions and app settings are enabled.

## 11. Buzzer Feedback

The firmware uses an active buzzer driven by a BC547 transistor on GPIO 17.

| Trigger | Buzzer pattern |
|---|---|
| UP / DOWN / LEFT / RIGHT | One short beep |
| OK | One slightly longer beep |
| BACK | One short beep |
| Startup | Two short beeps |
| Wi-Fi connected | Two short beeps |
| Wi-Fi disconnected | Three short beeps |
| New notification | Two short beeps |
| Incoming call | Repeated beeps until dismissed or timeout |
| Event reminder | Three short beeps |
| Pairing successful | Two short beeps |
| Invalid pairing PIN / invalid action | One long beep |

Buzzer feedback can be enabled or disabled through the app's sound setting. A fixed active buzzer does not support volume adjustment through this circuit.

## 12. Device Behaviour and Storage

- The ESP32 stores pairing information and selected settings in its Preferences/NVS storage.
- Events and notifications are maintained by the firmware and exposed through its local API.
- The device retries Wi-Fi connection periodically after a disconnection.
- The device obtains network time using NTP when internet access is available.
- Event reminders depend on the device having valid time.
- The local web server uses port 80.

## 13. Local API Overview

The companion application communicates with the ESP32 through a local HTTP API. The firmware exposes these routes:

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/api/hello` | Device discovery / firmware information |
| POST | `/api/pair` | Pair using the active pairing PIN |
| POST | `/api/unpair` | Remove the paired app token |
| GET | `/api/ping` | Authenticated connection check |
| GET | `/api/status` | Device status |
| POST | `/api/time` | Time synchronization |
| GET | `/api/config` | Read device settings |
| POST | `/api/config` | Update device settings |
| GET | `/api/events` | Read events |
| DELETE | `/api/events` | Delete an event |
| POST | `/api/events/sync` | Synchronize events |
| GET | `/api/notifications` | Read notifications |
| POST | `/api/notifications` | Add/receive a notification |
| DELETE | `/api/notifications` | Delete a notification |
| POST | `/api/notifications/read` | Mark a notification as read |
| POST | `/api/call/incoming` | Send incoming caller information |
| GET | `/api/call/action` | Query call action state |
| POST | `/api/call/dismiss` | Dismiss the call alert |

Pairing creates an authentication token. Protected API requests require the token in the `X-ARES-Token` header. Do not expose a paired device's token publicly.

## 14. Troubleshooting

### TFT remains blank
- Check display VCC and GND.
- Confirm the ST7735 driver and initialization sequence match the display module.
- Check CS, DC, RESET, MOSI and SCLK wiring.
- Confirm the display module is compatible with 3.3 V logic.
- Check the GPIO1/GPIO3 serial-pin warning above.

### ESP32 does not connect to Wi-Fi
- Confirm the SSID and password.
- Use a 2.4 GHz Wi-Fi network if required by your ESP32 board.
- Check that the router allows local clients to communicate.
- Confirm that credentials were saved in the firmware before upload.

### App cannot find or pair with the device
- Make sure the phone and ESP32 are on the same local network.
- Check the ESP32 IP address in the router.
- Try manual IP entry if mDNS discovery does not work.
- Start pairing on the device before scanning the QR/PIN.
- Check that the pairing code has not expired.

### Buzzer does not sound
- Confirm `buzzerEnabled` is enabled in the app/device settings.
- Check GPIO17 to the 1 kΩ base resistor.
- Verify the BC547 pinout from its datasheet.
- Check common ground between ESP32 and buzzer supply.
- Confirm buzzer polarity and rated supply voltage.

### Upload fails
- Use a USB data cable.
- Select the correct ESP32 board and serial port.
- Disconnect external circuits from UART0 pins if they interfere with flashing.
- Hold BOOT during connection if your board requires manual download mode.

## 15. Repository Structure

```text
Mr-ARES/
├── images/
│   ├── app.png
│   ├── circuit.jpeg
│   ├── prototype.png
│   └── screen.png
├── ARES_firmware.ino
├── LICENSE
└── README.md
```

The Android APK is distributed through the GitHub Release rather than committed as a large binary in the source tree.

## 16. Release

- Firmware version documented here: **1.3.0**
- Android companion app release: **v1.0.0**
- [Download Android APK](https://github.com/Abishek040/Mr-ARES/releases/download/v1.0.0/Mr.ARES.apk)
- [View all GitHub releases](https://github.com/Abishek040/Mr-ARES/releases)

## 17. Developer and Studio

**Developer:** Abishek A.  
**Studio:** TechDudes Studio  
**Project:** MR. ARES — Personal Desk Companion

Created by **Abishek A.** at **TechDudes Studio**.

- GitHub: [Abishek040](https://github.com/Abishek040)
- Website: [TechDudes](https://techdudes.in)

## 18. License and Third-Party Libraries

This repository is distributed under the license specified in the root [`LICENSE`](LICENSE) file. Review that file before redistributing or modifying the project.

Third-party libraries used by the firmware are maintained by their respective authors and may have separate license terms. In particular, review the licenses for Adafruit GFX, Adafruit ST7735, ArduinoJson and the QRCode library before redistribution.

---

<p align="center">
  <b>MR. ARES</b><br>
  Personal Desk Companion<br>
  Created by Abishek A. · TechDudes Studio
</p>
