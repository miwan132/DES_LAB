# Final Project Report: ATmega328PB Environmental Sensor & Data Logger

**Course:** Design Lab (Semester 5)  
**Project Identifiers:** `projekt_design_lab` (KiCad 10.0.6) · `atmega328pb_app` (C99 / AVR-GCC)  
**Date:** December 2, 2026

---

## 1. Project Specifications

| Parameter | Verified Specification |
| :--- | :--- |
| **Target Microcontroller** | Microchip ATmega328PB-A (8-bit AVR RISC, TQFP-32) |
| **System Clock** | 16 MHz external HC-49 quartz crystal (Y2) with 22 pF load capacitors (C3, C4) |
| **Memory Footprint (Compiled ELF)** | Flash: 16,480 B / 32,768 B (50.3%); SRAM: 1,028 B / 2,048 B (50.2%); EEPROM: 1 KB |
| **Power Input & Rails** | USB Type-C (J1, 5.1 kΩ CC1/CC2 Rd) supplying +5 V (/VCC); AMS1117-3.3 LDO (U3) generating +3.3 V for SD socket (J2); +3.3 V net assigned to BMP280 (U2) |
| **Environmental Sensor** | Bosch BMP280 (U2, LGA-8): Pressure 300–1100 hPa (±1 hPa abs., ±0.12 hPa rel.); Temp -40 to +85 °C (±0.5 °C @ 25 °C) |
| **Sensor Interface & Configuration** | TWI1 (I2C) @ 100 kHz on PE0/PE1, addr 0x76 (fallback 0x77), Normal mode, 1000 ms ODR, Standard res (1× T, 4× P), IIR coeff 4 |
| **Local Visual Output** | CA56-12CGKWA common-anode green 7-segment display (2 active digits: tens & ones °C), 1 kHz multiplex via Q5/Q6 (BC327) |
| **User Input** | 4×3 tactile keypad matrix (12 switches: SW1–SW3, SW5–SW7, SW9–SW11, SW13–SW15), 100 Hz scan, 60 ms debounce + 100 ms cooldown |
| **Non-Volatile Data Logging** | Full-size SD/SDHC socket (J2) via SPI0 (1 MHz), ChaN FatFs R0.16 (FAT/FAT32), appends to DANE.CSV |
| **Host Telemetry Interface** | Prolific PL2303GT USB-to-UART bridge (U5, SSOP-16) on USART0: 9600 bps, 8N1 (1 Hz sensor logs, status & key events) |
| **Status Indicators** | D1 (power rail /VCC indicator) and D2 (SPI Chip Select PC5/CS indicator) |
| **PCB Dimensions & Stackup** | 92.50 × 66.50 mm (6,151.25 mm²), 2-layer FR-4, 1.60 mm thickness, B.Cu solid GND pour (5,441.33 mm²) |
| **PCB Routing & Assembly** | 62 components on Top (46 SMD, 16 THT), 84 vias (0.635 mm drill), 0.3048 / 0.4064 mm traces, 0.2000 mm min clearance |
| **Firmware Toolchain** | CMake 3.20+ (Ninja), avr-gcc 16.1.0 (C99, -Os), avrdude (xplainedmini) |

## 2. Brief Description

This project implements a compact, USB-powered environmental monitoring and data-logging device built around the Microchip **ATmega328PB** 8-bit AVR microcontroller (`U1`) running at `16 MHz`. Ambient barometric pressure and temperature are measured by a Bosch **BMP280** digital sensor (`U2`) over the hardware `TWI1` (I2C) interface at `100 kHz`. Once per second, the firmware updates a two-digit common-anode **7-segment LED display** (`U4`) showing integer temperature in °C via `1 kHz` time-division multiplexing (`Q5`, `Q6`) and transmits live readings over **USART0** (`9600 bps, 8N1`) through a **PL2303GT** USB-to-UART bridge (`U5`) to a **USB Type-C** host connector (`J1`).

Local interaction is handled by a **4×3 tactile keypad matrix** (`12` switches) scanned every `10 ms` with software debouncing. Pressing any bottom-row action key (`13`, `14`, or `15`, corresponding to `SW13–SW15`) appends the latest temperature and pressure measurement to `DANE.CSV` on a full-size **SD/SDHC card** (`J2`) managed by **ChaN FatFs R0.16** over `SPI0`, powered by a dedicated **AMS1117-3.3** linear regulator (`U3`).

### 2.1 Schematic Revision Fixes Applied

All previously flagged schematic issues have been resolved in the updated schematic (`projekt_design_lab.kicad_sch`):

- **BMP280 `SDI` Net Assignment (`PE0`):** Reassigned `U2` `SDI` from `/PE2` to `/PE0` (`SDA1`), matching `twi1.c` and eliminating the keypad row 3 conflict and isolated `PE0` ERC warning.
- **BMP280 Supply Domain (`3.3 V`):** Moved `U2` (`VDD`, `VDDIO`), pull-ups `R9–R11`, and decoupling capacitors `C11–C12` from `5 V` `/VCC` to `/3.3V` *(note: connect `/3.3V` to `U3` `VO` when updating the PCB layout)*.
- **Indicator LED Polarity (`D1`, `D2`):** Rotated both LED symbols so anodes (`pin 2`) connect toward `/VCC` (`D1`) and `/PC5/CS` (`D2`), and cathodes (`pin 1`) drain through `R13`/`R30` to `GND`.
- **Unused Display Pins & BOM Alignment (`R29` removed):** Removed unused `R29` from the schematic (aligning BOM and PCB counts at exactly `62` components), removed the dangling `VCC` label, and added `no_connect` markers to unused `U4` `CA3`/`CA4` pins.

## 3. Block Diagram

![Hardware and Firmware System Block Diagram](assets/block_diagram.png)

- **Power Subsystem:** USB-C `VBUS` (`+5 V /VCC`) powers `U1`, `U4` (`Q5/Q6`), `U5`, and `D1`; `U3` (`AMS1117-3.3`) supplies `+3.3 V` for `J2`, and `U2` operates on the `3.3 V` domain.
- **Communication & I/O:** `TWI1` (`PE0/PE1`, `100 kHz`) connects `U1` to `U2`; `SPI0` (`PB3–PB5`, `PC5/CS`, `1 MHz`) connects `U1` to `J2` (`D2` indicates `CS`); `USART0` (`PD0/PD1`) bridges to USB via `U5`; `PB0–PB2` and `PD2–PD7` drive `U4`; `PC0–PC4` and `PE2–PE3` form the `4×3` keypad.

## 4. List of Components Used (Bill of Materials)

Total components: **62** across **24** grouped items (matching both schematic and PCB layout 1:1).

| # | Designator(s) | Value / Part | Qty | Circuit Function |
| :--- | :--- | :--- | :---: | :--- |
| 1 | `U1` | `ATmega328PB-A` | 1 | 8-bit AVR MCU, TQFP-32 (16 MHz, TWI1, SPI0, USART0, Timer2) |
| 2 | `U2` | `BMP280` | 1 | Digital barometric pressure & temperature sensor, LGA-8 (3.3 V) |
| 3 | `U3` | `AMS1117-3.3` | 1 | 3.3 V, 1 A LDO linear voltage regulator, SOT-223 |
| 4 | `U4` | `CA56-12CGKWA` | 1 | 4-digit 7-segment common-anode green LED display (2 digits active) |
| 5 | `U5` | `PL2303GT` | 1 | USB 2.0 Full-Speed to UART bridge controller, SSOP-16 |
| 6 | `Y2` | `16 MHz` | 1 | 16 MHz HC-49 through-hole quartz crystal resonator |
| 7 | `J1` | `USB Type-C (16-pin)` | 1 | 16-pin USB 2.0 Type-C SMD receptacle (power & data) |
| 8 | `J2` | `SD Card Socket` | 1 | Full-size SMD SD/SDHC card socket |
| 9 | `Q5, Q6` | `BC327` | 2 | PNP BJT (45 V, 0.8 A, TO-92) high-side digit anode drivers |
| 10 | `D1, D2` | `LED` | 2 | 0805 SMD indicator LEDs (D1 power rail, D2 SD CS activity) |
| 11 | `SW1–SW3, SW5–SW7, SW9–SW11, SW13–SW15` | `Tactile Switch` | 12 | 6×6 mm through-hole push buttons (4×3 keypad matrix) |
| 12 | `C1, C2, C5, C9, C11` | `100 nF` | 5 | 0805 SMD ceramic decoupling capacitors (/VCC, VO_33, U3, U2) |
| 13 | `C3, C4` | `22 pF` | 2 | 0805 SMD crystal load capacitors for Y2 |
| 14 | `C6` | `4.7 µF` | 1 | 0805 SMD bulk decoupling capacitor on /VCC near USB-C |
| 15 | `C7, C8` | `10 µF` | 2 | 0805 SMD input/output capacitors for AMS1117-3.3 (U3) |
| 16 | `C12` | `1 µF` | 1 | 0805 SMD local bypass capacitor on BMP280 (U2) |
| 17 | `R1, R2` | `22 Ω` | 2 | 0805 SMD USB D− / D+ series matching resistors |
| 18 | `R16, R17, R20–R24` | `220 Ω` | 7 | 0805 SMD 7-segment cathode (a–g) current-limiting resistors |
| 19 | `R3, R4, R27, R28, R30` | `1 kΩ` | 5 | 0805 SMD series UART (R3, R4), Q5/Q6 base (R27, R28), D2 LED (R30) |
| 20 | `R5` | `1.5 kΩ` | 1 | 0805 SMD USB Full-Speed D+ pull-up to PL2303GT VO_33 |
| 21 | `R6` | `2 kΩ` | 1 | 0805 SMD pull-up on PL2303GT ~RESET to VO_33 |
| 22 | `R13` | `2.7 kΩ` | 1 | 0805 SMD current-limiting resistor for power LED D1 |
| 23 | `R7, R8` | `5.1 kΩ` | 2 | 0805 SMD USB-C CC1/CC2 UFP sink configuration pull-downs |
| 24 | `R9–R12, R14, R15, R18, R19` | `10 kΩ` | 8 | 0805 SMD BMP280 pull-ups/SDO (R9–R12) & SD SPI series resistors (R14–R19) |

## 5. Schematic Diagram & PCB Layout

### 5.1 Electrical Schematic Diagram

![Updated Electrical Schematic Diagram](assets/schematic.png)

| Subsystem | MCU Pin(s) | Hardware Connection |
| :--- | :--- | :--- |
| **Display Cathodes (a–g)** | `PB0, PD7, PD6, PD5, PD4, PD3, PD2` | U4 pins 11, 7, 4, 2, 1, 10, 5 via 220 Ω (R16, R17, R20–R24) |
| **Display Digit Anodes (CA2, CA1)** | `PB1, PB2` | Q5, Q6 (BC327) bases via 1 kΩ (R27, R28) → U4 pins 9, 12 |
| **SD Card SPI0 & CS** | `PB3 (MOSI), PB4 (MISO), PB5 (SCK), PC5 (CS)` | J2 pins 2, 7, 5, 1 via 10 kΩ (R15, R19, R18, R14); D2 on PC5 |
| **Keypad Matrix Rows (Out)** | `PC1, PC0, PE3, PE2` | Rows 0–3: SW1–SW3, SW5–SW7, SW9–SW11, SW13–SW15 |
| **Keypad Matrix Cols (In, PU)** | `PC2, PC3, PC4` | Columns 0–2 with internal pull-ups enabled |
| **BMP280 TWI1 (I2C)** | `PE0 (SDA1), PE1 (SCL1)` | U2 SDI / SCK with 10 kΩ pull-ups (R10, R11) to 3.3 V |
| **USART0 Serial Telemetry** | `PD0 (RXD0), PD1 (TXD0)` | PL2303GT TXD / RXD via 1 kΩ (R3, R4), 9600 bps 8N1 |
| **External Clock Oscillator** | `PB6 (XTAL1), PB7 (XTAL2)` | 16 MHz crystal Y2 + 22 pF load capacitors C3, C4 |

### 5.2 PCB Layout — Top Layer (`F.Cu` + `F.Silkscreen` + `Edge.Cuts`)

![PCB Top Copper and Silkscreen Layer](assets/pcb_top_layer.png)

- **Board Outline & Placement:** `92.50 × 66.50 mm`, 2-layer `1.60 mm` FR-4. All `62` components (`46` SMD, `16` THT) sit on the Top side: `U4` and `Q5/Q6` on the left, `4×3` keypad (`SW1–SW15`) bottom-center, `U1` and `Y2` center-left, `U2` and `U3` top-center, `J2` top-right, and `U5` + `J1` bottom-right.
- **Top Copper (`F.Cu`):** `1,098.37 mm²` copper area, `0.4064 mm` (`486` segments) and `0.3048 mm` (`42` segments) trace widths, `0.2000 mm` min clearance.

### 5.3 PCB Layout — Bottom Layer (`B.Cu` + `Edge.Cuts`, Bottom View / Mirrored)

![PCB Bottom Copper Layer (Mirrored)](assets/pcb_bottom_layer.png)

- **Bottom Copper (`B.Cu`):** Continuous `GND` polygon pour (`5,441.33 mm²`, `0.50 mm` clearance with thermal reliefs) plus short signal jumper traces routed through `84` vias (`0.635 mm` drill). KiCad DRC confirms `0` unconnected pads and `0` copper clearance errors.

### 5.4 3D Board Assembly Views

![3D Rendered Top View](assets/pcb_3d_top.png)

![3D Rendered Bottom View](assets/pcb_3d_bottom.png)

## 6. Description of the Developed Software

### 6.1 Build Environment & Resource Usage

The firmware is written in **C99** (`design_lab_code/src/main.c` and modular drivers in `design_lab_code/lib/`) and built with **CMake** and **Ninja** using `avr-gcc 16.1.0` targeting `atmega328pb` at `16 MHz`. Dead-code section stripping keeps the compiled binary compact at **16,480 B Flash** (`50.3%`) and **1,028 B static SRAM** (`50.2%`).

### 6.2 Initialization & Main Control Loop

At startup, `main()` initializes the BMP280 sensor (`0x76` / `0x77`, normal mode, `1000 ms` ODR, IIR filter ×4), UART (`9600 bps, 8N1`), keypad matrix, and 7-segment display. It then mounts the SD card via FatFs, opens or creates `DANE.CSV` (writing the column header if empty), and starts the `1 kHz` `Timer/Counter2` interrupt.

In the main loop, the firmware responds to two asynchronous event flags set by the timer interrupt: every `1 s` it reads temperature and pressure from the BMP280, updates the two-digit integer temperature (°C) shown on the display, and prints formatted readings over UART; whenever a debounced keypad press occurs, it reports the key code over UART and, for bottom-row keys `13`, `14`, or `15`, appends a numbered CSV measurement line to `DANE.CSV` and closes the file to commit FAT32 metadata.

### 6.3 Timer Interrupt Tasks (`1 kHz`)

The `TIMER2_COMPA` interrupt runs every `1 ms` and handles three time-critical background tasks without blocking the main loop:
- **Display Multiplexing (`1 kHz`):** Alternates between the tens and ones digits on every interrupt (`500 Hz` refresh per digit).
- **Measurement Timing (`1 Hz`):** Signals the main loop once every `1,000 ms` to acquire a new sensor sample.
- **Keypad Scanning & Debouncing (`100 Hz`):** Scans the `4×3` switch matrix every `10 ms`, requiring `6` consecutive matching reads (`60 ms`) to validate a press followed by a `100 ms` post-release cooldown.

## 7. Library Functions Utilized

### 7.1 Project Driver Modules (`lib/`)

| Module | Functions Utilized | Role in Application |
| :--- | :--- | :--- |
| `twi1.h / twi1.c` | `twi1_init(), twi1_start(), twi1_send(), twi1_receive(), twi1_stop()` | Direct-register I2C master driver on TWI1 (100 kHz, timeout-guarded). |
| `bmp280.h / bmp280.c` | `bmp280_port_init(), bmp280_port_read()` | Sensor wrapper binding TWI1 callbacks to the Bosch BMP2 API (0x76/0x77, normal mode, 1 s ODR). |
| `uart.h / uart.c` | `uart_init(), uart_send()` | USART0 serial transmitter at 9600 bps, 8N1 for telemetry and diagnostics. |
| `display.h / display.c` | `display_init(), set_digit()` | 7-segment digit lookup and port output driver for 2-digit multiplexing. |
| `keypad.h / keypad.c` | `keypad_init(), keypad_position()` | 4×3 row/column matrix scanner returning key codes 1–3, 5–7, 9–11, 13–15 (0 if idle). |
| `fatfs/sdcard.h / .c` | `sd_init(), sd_read(), sd_write()` | SPI0 SD/SDHC block driver (1 MHz, CMD0/CMD8/ACMD41 init, 512 B CMD17/CMD24 transfers). |
| `fatfs/diskio.h / .c` | `disk_status(), disk_initialize(), disk_read(), disk_write(), disk_ioctl()` | ChaN FatFs physical drive 0 interface bridging sdcard.c to the filesystem layer. |

### 7.2 External & Standard Libraries

| Library | Functions / Macros Utilized | Role in Application |
| :--- | :--- | :--- |
| **Bosch BMP2 Sensor API (v1.0.1)** | `bmp2_init(), bmp2_set_config(), bmp2_set_power_mode(), bmp2_get_sensor_data(), bmp2_compensate_data(), bmp2_get_regs(), bmp2_set_regs(), bmp2_soft_reset()` | Sensor ID verification, calibration readout, configuration, and 32-bit fixed-point temperature/pressure compensation. |
| **ChaN FatFs (R0.16)** | `f_mount(), f_open(), f_write(), f_close(), f_size()` | FAT/FAT32 volume mounting and append-mode logging to DANE.CSV (8.3 short filenames, tiny buffer mode). |
| **AVR-LibC & C99 stdlib** | `ISR(TIMER2_COMPA_vect), sei(), ATOMIC_BLOCK(), _delay_ms(), _delay_us(), snprintf(), itoa(), labs()` | 1 kHz hardware timer interrupt, atomic display updates, short delays, and integer/string formatting. |
