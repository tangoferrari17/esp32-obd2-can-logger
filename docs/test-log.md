# Test Log

One entry per bench or vehicle session. Record what was tried, what happened and what changed, including failures. A failed session with a clear explanation is worth more than a vague success.

## Template

```
### YYYY-MM-DD — <bench | vehicle: year make model>
**Goal:**
**Setup:** firmware commit, wiring changes, ignition state
**Result:**
**Evidence:** log file name, serial output excerpt, photo
**Next:**
```

---

### 2026-10 — Bench: SD card
**Goal:** Verify SD read/write on the ESP32 SPI bus.
**Setup:** SD breakout soldered and wired to the shared SPI bus.
**Result:** Read/write verified with a test sketch.
**Next:** MCP2515 loopback self-test on hardware, then first vehicle connection.

### 2026-10-09 — Bench: MCP2515 loopback + SD on shared SPI bus
**Goal:** Confirm the MCP2515 talks to the ESP32 over SPI and that SD logging still works with both devices on the bus.
**Setup:** MCP2515 on the shared SPI bus (SCK 18 / MISO 19 / MOSI 23), CS on GPIO 5, 8 MHz crystal, USB power. SD CS is on GPIO 15 (config.h previously assumed 13; changed to match the real wiring). CAN-H/CAN-L not connected.
**Result:** Loopback self-test passed. After the SD CS fix the card mounted and the logger opened `/log_001.csv`. Every PID row logged as `tx_error` or `timeout`, which is expected with no bus attached. The first run failed SD init (`Card Failed! cmd 0x00`) because the firmware was selecting the wrong CS pin.
**Not yet verified:** the CAN bitrate/crystal setting (loopback is internal and does not exercise it), and the contents of the CSV on a computer (no card reader yet).
**Evidence:** serial output of the passing loopback and `Logging to /log_001.csv`.
**Next:** Read the CSV on a laptop; first vehicle connection (parked, ignition on) with a real RPM response.

### 2026-10-13 — Bench: SSD1306 OLED on I2C
**Goal:** Wire the OLED and confirm the ESP32 can address it and draw text.
**Setup:** OLED VCC to 3V3, GND to GND, SDA to GPIO 33, SCL to GPIO 32 (moved off the default 21/22 for wiring layout). USB power. CAN-H/CAN-L not connected. Standalone Arduino sketches, not yet part of the logger firmware.
**Result:** An I2C scan found one device at `0x3C`. A second sketch initialised the display with Adafruit SSD1306 + GFX and rendered text on screen. The panel is two-color (yellow and blue bands); band boundaries are noted in the bench sketch for layout later.
**Not yet verified:** the OLED has not been driven by the logger firmware or shown live CAN data.
**Next:** Add a small display module to the logger (SD/CAN status, row count, then live PID values). Still open from the Oct 9 entry: CSV contents on a computer, then the first vehicle connection.

### 2026-10-15 — Bench: SD logging in the combined sketch (SdFat)
**Goal:** Log one row per second to the SD card from a combined bench sketch (MCP2515 loopback + OLED + SD) and read it back over Serial.
**Setup:** Standalone Arduino sketch `MCP2515-OLED-SD` (not part of the PlatformIO firmware tree). MCP2515 in loopback mode, OLED on GPIO 33/32, SD CS on GPIO 15, shared SPI bus, USB power. CAN-H/CAN-L not connected. SD library: SdFat, `SdSpiConfig(15, SHARED_SPI, SD_SCK_MHZ(16))`.
**Result:** Rows of `ms, rpm` written once per second and read back on the next boot with `dumpLog()`: timestamps 1000 ms apart, RPM 1726 on every row (the loopback test frame). The OLED showed the same RPM.
**What was learned about the card:** The 64 GB card ships exFAT. The ESP32 Arduino `SD` library failed to mount it even after a FAT32 format (`f_mount failed: (13) There is no valid FAT volume`), while SdFat's SdInfo reported FAT32 and SdFat mounted and wrote to it. The FAT32 format was done with SdFat's SdFormatter example, with the exFAT branch of `formatCard()` replaced by `fatFormatter` and `SPI_CLOCK` lowered from 50 MHz to 16 MHz (at 50 MHz the formatter failed with a `READ_TOKEN` error on the breadboard wiring).
**Not yet verified:** the PlatformIO firmware still uses the ESP32 `SD` library, so it has not been run against this card. The CAN bitrate on a real bus is still unverified.
**Next:** Move the firmware's SD logging to SdFat (or use a card of 32 GB or less); identify the OBD-II pigtail wires and connect CAN-H/CAN-L to the module; first vehicle connection.

### 2026-11-27 — Bench: OBD-II pigtail wired to MCP2515, car-mode sketch
**Goal:** Identify the OBD-II pigtail wires, connect ground and CAN-H/CAN-L to the MCP2515 module, and check the car-mode sketch (normal mode) on the bench.
**Setup:** Pigtail unplugged from any vehicle. Wires identified by continuity with a throwaway ESP32 tester sketch (GPIO 4 INPUT_PULLUP, jumper probes, 0 = connected) because the multimeter battery was dead. The seller's color chart matched: pin 4 Orange (chassis ground), pin 5 Yellow (signal ground), pin 6 Green (CAN-H), pin 14 Brown/White (CAN-L), pin 16 Green/White (+12V). The pin 4 wire is spliced to a male jumper, soldered, and plugged into the breadboard GND rail. CAN-H and CAN-L are in the module's screw terminals, 120 ohm termination jumper off. Standalone Arduino sketch `MCP2515-OLED-SD_car` (setNormalMode, request ID 0x7DF, request {02 01 0C}, rpm reset to -1 each cycle), not the PlatformIO firmware. USB power.
**Result:** Continuity checks all as expected. The ground wire connects to pin 4 and not to pin 16, and the soldered jumper reads connected to GND. Green reaches pin 6 and Brown/White reaches pin 14 (not swapped). H and L are not shorted to each other or to pin 16. The sketch prints "CAN Initialized!" in normal mode at 500 kbps. With no bus attached, sendMessage returns 4 (ERROR_FAILTX) and then 2 (ERROR_ALLTXBUSY) and replies time out, which is expected with no node to acknowledge.
**Not yet verified:** Real CAN traffic, the bitrate and crystal setting on a real bus, an ECU response. The pin 16 (+12V) wire and the unused pigtail wires are still uninsulated. The 1k/2k divider on MCP2515 SO to GPIO 19 is not installed (no resistors yet).
**Evidence:** Serial output of the no-bus run; tester sketch readings in the Serial Monitor.
**Next:** Fresh log filename and CSV header; buy resistors, electrical tape and heat shrink; install the SO divider; insulate pin 16 and the unused wires; first vehicle session (parked, ignition on).

### 2026-12-11 — vehicle: 2018 Mini Countryman S
**Goal:** First vehicle connection: get a real RPM response.
**Setup:** Standalone sketch `MCP2515-OLED-SD_car`, normal mode, 500 kbit/s, 8 MHz crystal, request on 0x7DF. MCP2515 SO divider not installed.
**Result:** RPM read 0 with the engine off, then live RPM at idle that followed the throttle when revved.
**Evidence:** Live readings during the session.
**Next:** Log a real drive.

### 2026-12-13 — vehicle: 2018 Mini Countryman S
**Goal:** First logged drive, running untethered.
**Setup:** Same sketch, ESP32 powered from a USB battery pack, live RPM on the OLED. SO divider still not installed.
**Result:** One continuous session of 37.9 minutes, 2,274 rows at one per second, no -1 rows. RPM was 0 for the first few seconds before the engine started; peak 4,417. Stopped a couple of times to adjust the unit on the floor. The jumper wiring is loose in places and tangles easily.
**Evidence:** `/Mini_12_11.csv` on the SD card (includes earlier sessions), `docs/data/mini_drive_2026-12-13.csv`, `docs/img/mini_rpm_2026-12-13.png`.
**Next:** Install the SO divider, add speed and coolant PIDs, secure the unit.

### 2026-12-17 - vehicle: 2018 Mini Countryman S
**Goal:** Find out which Mode 01 PIDs the car supports, then log the useful ones at idle as a first diagnosis of a slightly rough idle.
**Setup:** Two standalone Arduino sketches, not yet in this repo: `Car_PID_Request` (asks 0x00, 0x20, 0x40 and prints each PID as supported or not over Serial) and `MCP2515-OLED-SD_car_PIDs` (request one typed PID, decode it, one row per second to `/MINI_12_17.csv` as `ms, PID, value`). Normal mode, 500 kbit/s, 8 MHz crystal, request on 0x7DF. SO divider (1k/2k) installed.
**Result:** The scan finished and the car answered all three requests. 41 of the 96 PIDs from 0x01 to 0x60 are marked supported, including 0x20 and 0x40, which only mean the next block exists. Then one PID at a time at idle, 14 to 30 s each. Coolant was 104 C for the whole run. Idle RPM 694 to 714. MAF 2.19 to 2.27 g/s. Short-term fuel trim -0.78 to +0.78 %, long-term trim +0.78 % steady. MAP 79 kPa, absolute load 16.1 to 16.9 %. O2S1 lambda 0.99 to 1.00, commanded lambda 1.00. Intake air 38 C (the car stopped replying to this one after 14 s). Timing advance 0.5 to 3.5 degrees, the one signal that moved noticeably.
**Evidence:** `docs/data/pid_scan_mini_2026-12-17.txt` (raw scan output), `docs/data/mini_idle_2026-12-17.csv` (idle rows), `docs/img/mini_idle_pids_2026-12-17.png` (one panel per PID). The raw serial dump is kept locally.
**Not yet verified:** The data is one sample per second, so it cannot show quick RPM wobble. Whether the timing swing relates to the rough idle is unknown. The scan only says what the car claims to support, and the main sketch cannot decode the flag-type PIDs (0x01, 0x03, 0x13, 0x1C, 0x41, 0x51).
**Next:** Log faster than one sample per second to check for quick RPM wobble.
