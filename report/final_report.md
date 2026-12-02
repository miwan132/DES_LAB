# Final Project Report: ATmega328PB Environmental Sensor & Data Logger

**Course:** Design Lab (Semester 5)  
**Project Identifiers:** `projekt_design_lab` (Hardware / KiCad 10.0.6) · `atmega328pb_app` (Firmware / C99 AVR-GCC)  
**Date:** December 2, 2026

---

## 1. Project Specifications

| Parameter | Specification |
| :--- | :--- |
| **Target Microcontroller** | Microchip ATmega328PB-A (8-bit AVR RISC, TQFP-32 package) |
| **System Clock** | 16 MHz external HC-49 quartz crystal (Y2) with 22 pF load capacitors (C3, C4) |
| **Memory Footprint (Compiled ELF)** | Flash: 16,480 B / 32,768 B (50.3%); SRAM: 1,028 B / 2,048 B (50.2%); EEPROM: 1 KB available |
| **Power Input & Rails** | USB Type-C (J1, 16-pin, 5.1 kΩ CC1/CC2 Rd) supplying +5 V (/VCC); AMS1117-3.3 LDO (U3) supplying +3.3 V to SD socket (J2) |
| **Environmental Sensor** | Bosch BMP280 (U2, LGA-8): Pressure 300–1100 hPa (±1 hPa abs., ±0.12 hPa rel.); Temp -40 to +85 °C (±0.5 °C @ 25 °C) |
| **Sensor Interface & Configuration** | TWI1 (I2C) @ 100 kHz, addr 0x76 (fallback 0x77), Normal mode, ODR = 1000 ms, Standard res (1× T, 4× P), IIR coeff 4 |
| **Local Visual Output** | CA56-12CGKWA common-anode green 7-segment display (2 active digits: tens & ones °C), 1 kHz multiplex via Q5/Q6 (BC327) |
| **User Input** | 4×3 tactile keypad matrix (12 switches: SW1–SW3, SW5–SW7, SW9–SW11, SW13–SW15), 100 Hz scan, 60 ms debounce + 100 ms cooldown |
| **Non-Volatile Data Logging** | Full-size SD/SDHC socket (J2) via SPI0 (f_CPU/16 = 1 MHz), ChaN FatFs R0.16 (FAT/FAT32), appends to DANE.CSV |
| **Host Telemetry Interface** | Prolific PL2303GT USB-to-UART bridge (U5, SSOP-16) on USART0: 9600 bps, 8N1 (1 Hz sensor logs, init & key events) |
| **Status Indicators** | D1 (power rail /VCC indicator) and D2 (SPI Chip Select PC5/CS indicator) |
| **PCB Dimensions & Stackup** | 92.50 × 66.50 mm (6,151.25 mm²), 2-layer FR-4, 1.60 mm thickness, B.Cu solid GND pour (5,441.33 mm²) |
| **PCB Routing & Assembly** | 62 placed parts on Top (46 SMD, 16 THT), 84 vias (0.635 mm drill), 0.3048 / 0.4064 mm traces, 0.2000 mm min clearance |
| **Firmware Toolchain** | CMake 3.20+ (Ninja), avr-gcc 16.1.0 (C99, -Os, -Wl,--gc-sections), avrdude (xplainedmini) |

## 2. Brief Description

This project implements a compact, standalone embedded environmental monitoring and data-logging unit built around the Microchip **ATmega328PB** 8-bit AVR microcontroller (`U1`) clocked at `16 MHz`. The device continuously measures ambient barometric pressure and temperature using a Bosch **BMP280** digital sensor (`U2`) over the hardware `TWI1` (I2C) bus at 100 kHz. Once per second, the firmware updates a two-digit common-anode **7-segment LED display** (`U4`) with the integer ambient temperature (in °C) using 1 kHz time-division multiplexing via PNP high-side transistors (`Q5`, `Q6`) and transmits formatted telemetry over **USART0** (`9600 bps, 8N1`) through a **PL2303GT** USB-to-UART bridge (`U5`) connected to a **USB Type-C** receptacle (`J1`).

A **4×3 tactile keypad matrix** (12 push buttons) provides local user interaction scanned every 10 ms with software debouncing and release cooldown. Pressing any of the bottom-row action keys (key codes `13`, `14`, or `15`, corresponding to `SW13–SW15`) logs the most recent temperature and pressure measurement as a semicolon-delimited record in `DANE.CSV` on a full-size **SD/SDHC card** (`J2`). Storage management relies on a custom low-level SPI0 block driver (`sdcard.c`) integrated with the **ChaN FatFs R0.16** FAT/FAT32 filesystem module, with a dedicated **AMS1117-3.3** LDO regulator (`U3`) powering the 3.3 V card rail.

### Hardware Verification & Revision Notes

Cross-checking the KiCad 10.0.6 ERC/DRC reports, schematic netlist, and compiled C firmware revealed the following verified design details:

1. **BMP280 `SDI` Net Assignment (`PE2` vs. `PE0`):** `twi1.c` drives hardware `TWI1` on `PE0` (`SDA1`, pin 3) and `PE1` (`SCL1`, pin 6). On the current schematic (`projekt_design_lab.kicad_sch`), `U2` pin 3 (`SDI`) is labeled `/PE2` (shared with keypad row 3), leaving `U1` pin 3 (`/PE0`) isolated (`erc.rpt`: `isolated_pin_label`).
2. **BMP280 Supply Voltage Domain:** `U2` (`VDD`/`VDDIO`) is tied to `/VCC` (`VBUS`, nominally 5 V), whereas the Bosch BMP280 datasheet specifies `1.71–3.6 V` (`VDD`) and `1.2–3.6 V` (`VDDIO`).
3. **SD Card Level Translation:** `J2` is powered at `3.3 V` by `U3`, while the 5 V SPI0 lines (`PB3–PB5`, `PC5`) connect through `10 kΩ` series resistors (`R14, R15, R18, R19`) rather than active or resistor-divider level shifters.
4. **Indicator LED Orientation (`D1`, `D2`):** Both `Device:LED` symbols have pin 1 (cathode `K`) wired toward `/VCC` (`D1`) and `/PC5/CS` (`D2`), with pin 2 (anode `A`) connected through `R13`/`R30` to `GND`.
5. **Digit Driver Polarity (`Q5`, `Q6` vs. `display.c`):** `Q5`/`Q6` are `BC327` PNP high-side emitters to `/VCC` (active when base is driven LOW), whereas `display.c` clears `PB1`/`PB2` LOW during blanking and drives `PB1`/`PB2` HIGH to select digits.
6. **Schematic vs. PCB Component Count (`R29`):** The schematic BOM includes 63 symbols (`R29` = `220 Ω` on `DPX` with pad 2 unconnected), whereas 62 footprints are placed on the PCB because `R29` was omitted from layout.
7. **CSV Pressure Column Header:** `main.c` writes the header `Nr;Temp_C;Cisnienie_hPa`, while the value logged (`pressure_pa`) is raw compensated pressure in Pascals (`Pa`, e.g., `101325`).

## 3. Block Diagram

![Hardware and Firmware System Block Diagram](assets/block_diagram.png)

**Signal & Power Flow Summary:**

- **Power Subsystem:** USB-C `VBUS` (`+5 V /VCC`) powers `U1`, `U2`, `U4` (`Q5/Q6`), `U5`, and `D1`; `U3` (`AMS1117-3.3`) generates `+3.3 V` dedicated to `J2`.
- **Sensing & Storage Buses:** `TWI1` (`100 kHz` I2C) connects `U1` to `U2`; `SPI0` (`1 MHz`) connects `U1` to `J2` with `PC5/CS` also driving indicator `D2`.
- **Human-Machine & Host Interfaces:** `PB0` and `PD2–PD7` drive 7-segment cathodes while `PB1–PB2` drive digit transistors `Q5–Q6`; `PC0–PC4` and `PE2–PE3` form the `4×3` keypad matrix; `USART0` (`PD0–PD1`) connects to `U5` (`PL2303GT`) for USB Virtual COM telemetry.

## 4. List of Components Used (Bill of Materials)

Total schematic components: **63** across **24** unique line items (**62** placed on the PCB; `R29` unplaced).

| # | Designator(s) | Value / Part | Footprint / Package | Qty | Circuit Function |
| :--- | :--- | :--- | :--- | :---: | :--- |
| 1 | `U1` | `ATmega328PB-A` | `Package_QFP:TQFP-32_7x7mm_P0.8mm` | 1 | 8-bit AVR MCU (16 MHz, TWI1, SPI0, USART0, Timer2) |
| 2 | `U2` | `BMP280` | `Package_LGA:Bosch_LGA-8_2x2.5mm_P0.65mm_ClockwisePinNumbering` | 1 | Digital barometric pressure & temperature sensor |
| 3 | `U3` | `AMS1117-3.3` | `Package_TO_SOT_SMD:SOT-223-3_TabPin2` | 1 | 3.3 V, 1 A LDO linear voltage regulator for SD card |
| 4 | `U4` | `CA56-12CGKWA` | `Display_7Segment:CA56-12CGKWA` | 1 | 4-digit 7-segment green LED display (2 digits active) |
| 5 | `U5` | `PL2303GT` | `Package_SO:SSOP-16_3.9x4.9mm_P0.635mm` | 1 | USB 2.0 Full-Speed to Full-Duplex UART bridge |
| 6 | `Y2` | `16MHz` | `elements:quartz` | 1 | 16 MHz HC-49 THT quartz crystal resonator |
| 7 | `J1` | `USB_C_Receptacle_USB2.0_16P` | `elements:usbc` | 1 | 16-pin USB Type-C SMD receptacle (power & USB 2.0) |
| 8 | `J2` | `SD_Card_Device` | `elements:sdcard` | 1 | Full-size SMD SD/SDHC card socket |
| 9 | `Q5, Q6` | `BC327` | `Package_TO_SOT_THT:TO-92_Inline` | 2 | PNP BJT (45 V, 0.8 A) high-side digit anode drivers |
| 10 | `D1, D2` | `LED` | `Resistor_SMD:R_0805_2012Metric` | 2 | 0805 SMD LEDs (D1 power rail, D2 SD CS activity) |
| 11 | `SW1–SW3, SW5–SW7, SW9–SW11, SW13–SW15` | `SW_Push_Dual_x2` | `elements:button` | 12 | 6×6 mm THT tactile push buttons (4×3 keypad matrix) |
| 12 | `C1, C2, C5, C9, C11` | `100n` | `Capacitor_SMD:C_0805_2012Metric` | 5 | 100 nF ceramic decoupling capacitors (/VCC, VO_33, U3, U2) |
| 13 | `C3, C4` | `22p` | `Capacitor_SMD:C_0805_2012Metric` | 2 | 22 pF crystal load capacitors for Y2 |
| 14 | `C6` | `4,7u` | `Capacitor_SMD:C_0805_2012Metric` | 1 | 4.7 µF bulk decoupling capacitor on /VCC near USB-C |
| 15 | `C7, C8` | `10u` | `Capacitor_SMD:C_0805_2012Metric` | 2 | 10 µF input/output capacitors for AMS1117-3.3 (U3) |
| 16 | `C12` | `1u` | `Capacitor_SMD:C_0805_2012Metric` | 1 | 1 µF local bypass capacitor on BMP280 (U2) |
| 17 | `R1, R2` | `22` | `Resistor_SMD:R_0805_2012Metric` | 2 | 22 Ω USB D− / D+ series impedance matching resistors |
| 18 | `R16, R17, R20–R24, R29*` | `220` | `Resistor_SMD:R_0805_2012Metric` | 8* | 220 Ω 7-segment cathode current limiters (*R29 DPX unplaced on PCB) |
| 19 | `R3, R4, R27, R28, R30` | `1k` | `Resistor_SMD:R_0805_2012Metric` | 5 | 1 kΩ series UART (R3, R4), Q5/Q6 base (R27, R28), D2 LED (R30) |
| 20 | `R5` | `1,5k` | `Resistor_SMD:R_0805_2012Metric` | 1 | 1.5 kΩ USB Full-Speed D+ pull-up to PL2303GT VO_33 |
| 21 | `R6` | `2k` | `Resistor_SMD:R_0805_2012Metric` | 1 | 2 kΩ pull-up on PL2303GT ~RESET to VO_33 |
| 22 | `R13` | `2,7k` | `Resistor_SMD:R_0805_2012Metric` | 1 | 2.7 kΩ current-limiting resistor for power LED D1 |
| 23 | `R7, R8` | `5,1k` | `Resistor_SMD:R_0805_2012Metric` | 2 | 5.1 kΩ USB-C CC1/CC2 UFP sink configuration pull-downs |
| 24 | `R9–R12, R14, R15, R18, R19` | `10k` | `Resistor_SMD:R_0805_2012Metric` | 8 | 10 kΩ BMP280 pull-ups/SDO (R9–R12) & SD SPI series resistors (R14–R19) |

## 5. Schematic Diagram & PCB Layout

### 5.1 Schematic Diagram

![Full Electrical Schematic Diagram](assets/schematic.png)

### 5.2 Microcontroller Pin Allocation Summary

| Subsystem | MCU Pin(s) | Hardware Connection |
| :--- | :--- | :--- |
| **Display Cathodes (a–g)** | `PB0, PD7, PD6, PD5, PD4, PD3, PD2` | U4 pins 11, 7, 4, 2, 1, 10, 5 via 220 Ω (R16, R17, R20–R24) |
| **Display Digit Anodes (CA2, CA1)** | `PB1, PB2` | Q5, Q6 (BC327) bases via 1 kΩ (R27, R28) -> U4 pins 9, 12 |
| **SD Card SPI0 & CS** | `PB3(MOSI), PB4(MISO), PB5(SCK), PC5(CS)` | J2 pins 2, 7, 5, 1 via 10 kΩ (R15, R19, R18, R14); D2 on PC5 |
| **Keypad Matrix Rows (Out)** | `PC1, PC0, PE3, PE2` | Rows 0..3: SW1–3, SW5–7, SW9–11, SW13–15 |
| **Keypad Matrix Cols (In, PU)** | `PC2, PC3, PC4` | Columns 0..2: internal pull-ups enabled in keypad_init() |
| **BMP280 TWI1 (I2C)** | `PE0 (SDA1), PE1 (SCL1)` | twi1.c configures PE0/PE1 @ 100 kHz; schematic routes U2 SDI to PE2* |
| **USART0 Serial Telemetry** | `PD0 (RXD0), PD1 (TXD0)` | PL2303GT TXD/RXD via 1 kΩ (R3, R4), 9600 bps 8N1 |
| **External Clock Oscillator** | `PB6 (XTAL1), PB7 (XTAL2)` | 16 MHz crystal Y2 + 22 pF load caps C3, C4 |

### 5.3 PCB Layout — Top Layer (`F.Cu` + `F.Silkscreen` + `Edge.Cuts`)

![PCB Top Copper and Silkscreen Layer](assets/pcb_top_layer.png)

- **Board Outline & Placement:** `92.50 × 66.50 mm`, 2-layer `1.60 mm` FR-4. All 62 populated footprints (46 SMD, 16 THT) reside on the Top side: `U4` (7-segment display) and `Q5/Q6` on the left, `4×3` keypad (`SW1–SW15`) at bottom-center, `U1` (`ATmega328PB`) and `Y2` (`16 MHz`) center-left, `U2` (`BMP280`) and `U3` (`AMS1117-3.3`) top-center, `J2` (SD socket) top-right, and `U5` (`PL2303GT`) + `J1` (USB-C) bottom-right.
- **Top Copper (`F.Cu`):** `1,098.37 mm²` copper area, `486` segments at `0.4064 mm` (16 mil) and `42` segments at `0.3048 mm` (12 mil), minimum clearance `0.2000 mm`.

### 5.4 PCB Layout — Bottom Layer (`B.Cu` + `Edge.Cuts`, Bottom View / Mirrored)

![PCB Bottom Copper Layer (Mirrored)](assets/pcb_bottom_layer.png)

- **Bottom Copper (`B.Cu`):** Primarily a solid `GND` polygon pour (`5,441.33 mm²`) with `0.50 mm` clearance and thermal reliefs, providing low-impedance ground return across the board.
- **Bottom Routing & Vias:** Short jumper traces route keypad columns/rows and SPI/TWI signal crossovers through `84` through-hole vias (`0.635 mm` drill, `1.143 mm` pad). KiCad DRC reports `0` unconnected pads and `0` copper clearance errors.

### 5.5 3D PCB Visualization (Top & Bottom Views)

![3D Rendered Top View](assets/pcb_3d_top.png)

![3D Rendered Bottom View](assets/pcb_3d_bottom.png)

## 6. Description of the Developed Software

### 6.1 Firmware Architecture & Build System

The firmware is written in **C99** under `design_lab_code/` (`src/main.c` and modular hardware drivers under `lib/`). It builds via **CMake** (`>= 3.20`) and **Ninja** (`avr-release` preset) using `avr-gcc 16.1.0` targeting `atmega328pb` at `F_CPU = 16000000UL` with `-Os -Wall -Wextra -ffunction-sections -fdata-sections` and linker dead-code elimination (`-Wl,--gc-sections`). The compiled ELF (`atmega328pb_app.elf`) uses **16,480 bytes of Flash** (`50.3%`) and **1,028 bytes of static SRAM** (`50.2%`).

### 6.2 Initialization Sequence (`main()`)

1. **Sensor Initialization:** `bmp280_port_init()` configures `TWI1` at 100 kHz, probes `BMP280` at `0x76` (fallback `0x77`), sets standard oversampling, 1000 ms ODR, and IIR filter coefficient 4, and activates normal mode.
2. **Peripheral Initialization:** `uart_init()` configures `USART0` (`9600 bps, 8N1`); `keypad_init()` initializes keypad row/column GPIO; `display_init()` configures display segment/digit outputs.
3. **Startup Diagnostics & SD Mount:** Reports `BMP280 OK` or error code over UART; calls `f_mount(&fs, "", 1)` to initialize the SD card via SPI0 and open/create `DANE.CSV` (`FA_WRITE | FA_OPEN_APPEND`), writing the header `Nr;Temp_C;Cisnienie_hPa\r\n` if empty before closing.
4. **System Tick Activation:** `system_timer_init()` configures `Timer/Counter2` in CTC mode (`OCR2A = 249`, prescaler `64`) for a `1 kHz` interrupt, followed by `sei()`.

### 6.3 Interrupt Service Routine (`ISR(TIMER2_COMPA_vect)` — 1 kHz)

- **Display Multiplexing (1 kHz):** Alternates every 1 ms (`500 Hz` refresh per digit) between `display_tens` (digit 1) and `display_ones` (digit 2) via `set_digit()`.
- **Sensor Measurement Tick (1 Hz):** Increments `stimer` to `1000` (1 s) and raises `sensor_event = 1` when cleared.
- **Keypad Scan & Debounce (100 Hz):** Every `10 ms` (`ktimer >= 10`), scans `keypad_position()`. A key press must persist for `6` consecutive identical scans (`~60 ms` debounce) before latching `key_code`, setting `key_event = 1`, and entering `key_cooldown = 1`. After key release (`test == 0`), a `10`-tick (`100 ms`) cooldown guards against bounce.

### 6.4 Main Event Loop

- **Key Event Handler:** Clears `key_event`, transmits `Wcisnięty klawisz: <code>` over UART, and for keys `13`, `14`, or `15` opens `DANE.CSV` in append mode, calls `dopisz_pomiar(temperature_c, pressure_pa)` (incrementing a static record counter `nr` and formatting `%lu;%s%ld.%02ld;%lu\r\n`), closes the file via `f_close(&plik)` to commit FAT32 directory metadata, and prints `SD OK`.
- **Sensor Event Handler:** Clears `sensor_event`, calls `bmp280_port_read(&temperature_c, &pressure_pa)`, computes integer `°C` tens and ones digits, atomically updates `display_tens` and `display_ones` inside `ATOMIC_BLOCK(ATOMIC_RESTORESTATE)`, and sends `BMP280 T=<t> C, P=<p> Pa` over UART.

## 7. Library Functions Utilized

### 7.1 Custom Peripheral & Driver Libraries (`lib/`)

| Module | Function Signature | Purpose & Implementation Details |
| :--- | :--- | :--- |
| `twi1.h / twi1.c` | `void twi1_init(void)` | Configures PE0/PE1 without internal pull-ups, sets TWBR1 = 72 (100 kHz @ 16 MHz), enables TWI1. |
| `twi1.h / twi1.c` | `int8_t twi1_start(void)` | Issues START / REPEATED START, polls TWINT1 with TWI1_TIMEOUT (60000), verifies 0x08/0x10. |
| `twi1.h / twi1.c` | `int8_t twi1_send(uint8_t value, uint8_t expected_status)` | Writes SLA+W/R, register, or data to TWDR1 and checks TWSR1 against expected status. |
| `twi1.h / twi1.c` | `int8_t twi1_receive(uint8_t *value, uint8_t acknowledge)` | Reads 1 byte from TWDR1 with ACK (TWEA1) or NACK and verifies 0x50/0x58 status. |
| `twi1.h / twi1.c` | `void twi1_stop(void)` | Transmits STOP (TWSTO1) and waits with timeout guard for bus release. |
| `bmp280.h / bmp280.c` | `int8_t bmp280_port_init(void)` | Initializes TWI1, probes 0x76 then 0x77, sets standard resolution, 1000 ms ODR, IIR×4, normal mode. |
| `bmp280.h / bmp280.c` | `int8_t bmp280_port_read(int32_t *temp_c_x100, uint32_t *press_pa)` | Fetches compensated temperature (0.01 °C) and pressure (Pa) via bmp2_get_sensor_data(). |
| `uart.h / uart.c` | `void uart_init(void)` | Initializes USART0 to 9600 baud, 8 data bits, no parity, 1 stop bit (TXEN0 enabled). |
| `uart.h / uart.c` | `void uart_send(const char *slowo)` | Polls UDRE0 and transmits null-terminated ASCII string sequentially over USART0. |
| `display.h / display.c` | `void display_init(void)` | Configures PB0–PB2 and PD2–PD7 as digital outputs for multiplexed display. |
| `display.h / display.c` | `void set_digit(uint8_t number, uint8_t selected_pin)` | Maps digit (0–9) via segment LUT numbers[10] to PB0/PD2–PD7 and asserts digit select. |
| `keypad.h / keypad.c` | `void keypad_init(void)` | Configures PC0–PC1 and PE2–PE3 as row outputs and PC2–PC4 as pulled-up column inputs. |
| `keypad.h / keypad.c` | `uint8_t keypad_position(void)` | Drives rows LOW sequentially with nop settling and returns key code (1–3, 5–7, 9–11, 13–15) or 0. |
| `fatfs/sdcard.h / .c` | `uint8_t sd_init(void)` | Initializes SPI0 (1 MHz), sends 80 clock cycles, executes CMD0, CMD8 (0x1AA), CMD55+ACMD41 (SDHC). |
| `fatfs/sdcard.h / .c` | `uint8_t sd_read(uint32_t sector, uint8_t *buf)` | Reads 512-byte sector via CMD17, awaits 0xFE data token, discards CRC16. |
| `fatfs/sdcard.h / .c` | `uint8_t sd_write(uint32_t sector, const uint8_t *buf)` | Writes 512-byte sector via CMD24 + 0xFE token, checks 0x05 response, polls busy wait. |
| `fatfs/diskio.h / .c` | `disk_status / disk_initialize / disk_read / disk_write / disk_ioctl` | ChaN FatFs physical drive 0 (pdrv == 0) wrapper over sdcard.c supporting CTRL_SYNC. |

### 7.2 External & Standard Libraries Utilized (Verified in Linked ELF)

| Library | Function / Macro | Role in Application |
| :--- | :--- | :--- |
| **Bosch BMP2 Sensor API (v1.0.1)** | `bmp2_init(struct bmp2_dev *dev)` | Reads chip ID (0x58) and 25 bytes of factory calibration trimming parameters from EEPROM. |
| **Bosch BMP2 Sensor API (v1.0.1)** | `bmp2_set_config(const struct bmp2_config *conf, struct bmp2_dev *dev)` | Writes oversampling mode, ODR standby time, IIR filter coefficient, and 3-wire SPI flag. |
| **Bosch BMP2 Sensor API (v1.0.1)** | `bmp2_set_power_mode(uint8_t mode, const struct bmp2_config *conf, struct bmp2_dev *dev)` | Applies sensor power mode (BMP2_POWERMODE_NORMAL) to ctrl_meas register. |
| **Bosch BMP2 Sensor API (v1.0.1)** | `bmp2_get_sensor_data(struct bmp2_data *comp_data, struct bmp2_dev *dev)` | Reads 6 raw ADC bytes (0xF7–0xFC) and triggers integer compensation. |
| **Bosch BMP2 Sensor API (v1.0.1)** | `bmp2_compensate_data(...) / bmp2_get_regs / bmp2_set_regs / bmp2_soft_reset` | 32-bit fixed-point compensation (BMP2_32BIT_COMPENSATION) & register I/O helpers. |
| **ChaN FatFs (R0.16)** | `f_mount(FATFS *fs, const TCHAR *path, BYTE opt)` | Mounts logical FAT/FAT32 drive 0 immediately (opt = 1) using disk_initialize(). |
| **ChaN FatFs (R0.16)** | `f_open(FIL *fp, const TCHAR *path, BYTE mode)` | Opens or creates DANE.CSV with FA_WRITE &#124; FA_OPEN_APPEND in 8.3 SFN mode. |
| **ChaN FatFs (R0.16)** | `f_write(FIL *fp, const void *buff, UINT btw, UINT *bw)` | Writes CSV header or measurement line to FAT file buffer. |
| **ChaN FatFs (R0.16)** | `f_close(FIL *fp) & f_size(fp)` | Flushes cached sector/directory metadata (f_sync) and closes file; checks existing byte size. |
| **AVR-LibC / C99 stdlib** | `ISR(TIMER2_COMPA_vect), sei(), ATOMIC_BLOCK(ATOMIC_RESTORESTATE)` | 1 kHz hardware timer interrupt, global IRQ enable, atomic 2-byte display update. |
| **AVR-LibC / C99 stdlib** | `_delay_ms(), _delay_us(), snprintf(), itoa(), labs()` | Busy-wait delays (sdcard.c, bmp280.c) and integer/string formatting (main.c). |
