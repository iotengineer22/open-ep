**English** | [日本語](README_jp.md)

# Open-EP PIXPAPER-213-C (4-Color E-Paper) × nRF9151-DK Smart Transit Timetable

A portable cellular IoT public transit timetable and live route display built with the **[Open-EP PIXPAPER-213-C](https://github.com/open-ep/pixpaper-213-c)** (2.13" 4-color e-paper: Black, White, Yellow, Red / 250×122 px) and **Nordic Semiconductor nRF9151-DK** (LTE-M / Hardware GNSS / Cortex-M33 / Zephyr RTOS).

It automatically finds the nearest public transit stop in Nagoya, Japan (Subway, Meitetsu, JR, Nagoya SRT, Municipal Bus), synchronizes Japan Standard Time (JST) via LTE-M NITZ / GNSS, and renders crisp 4-color departure cards, hourly timetables, and a dynamic 4-color vector transit map.

- **Featured Display**: [Open-EP PIXPAPER-213-C (GitHub)](https://github.com/open-ep/pixpaper-213-c) · [Open-EP Official Website](https://www.open-ep.org)

---

## 🎥 Live Hardware Demo

### Quick Preview (3× Speed GIF)

![Open-EP PIXPAPER-213-C 4-Color E-Paper 3x Demo](assets/demo_3x.gif)

### Full-Speed Video on YouTube

[![Open-EP PIXPAPER-213-C 4-Color E-Paper × nRF9151-DK Demo](https://img.youtube.com/vi/ppJJe_SWGp8/maxresdefault.jpg)](https://youtu.be/ppJJe_SWGp8)

▶ **Watch Full-Speed Demo**: https://youtu.be/ppJJe_SWGp8

- **`0:00`** — **SW1 (Nearest Station Departure Card)**: Urgent next departure highlighted in **Red** (≤5 min), 2nd train badge in **Yellow**
- **`0:03`** — Pressing **Button 2 (SW2)** on the nRF9151-DK (`LED2` + `LED4` ON during refresh)
- **`0:06`** — Open-EP PIXPAPER-213-C 4-color full refresh (~16 sec real time)
- **`0:22`** — **SW2 (6-Hour Focused Timetable)**: Current hour row highlighted in **Yellow**, next departure minute highlighted in **Red** with underline

---

## ✨ Key Features

- **Native 2bpp 4-Color Zephyr Driver (`src/epaper_213c.c`)**:
  - 4-color palette: `00`=Black, `01`=White, `10`=Yellow, `11`=Red (`250 × 32 B = 8,000 B` framebuffer, column-major, horizontally mirrored)
  - Full Open-EP PIXPAPER-213-C hardware compliance: inverted `BUSY` polarity (`HIGH`=Idle / `LOW`=Busy, 35 s timeout), official 17-command `INIT_SEQ`, and post-refresh panel parking (`RST=LOW, DC=LOW`)
  - 4-color drawing primitives + 550-glyph 16×16 Japanese bitmap font generated from open-source **DotGothic16** (SIL OFL 1.1)
- **Zero-Conflict Pinout (`boards/nrf9151dk_nrf9151_ns.overlay`)**:
  - Moves `DC#` to `D2 (P0.02)` so **all 4 onboard LEDs and all 4 buttons** remain 100% free
- **Cellular IoT & Positioning**:
  - LTE-M NITZ (`%XTIME`) + GNSS atomic clock JST time sync (0 bytes data usage)
  - Background hardware GNSS positioning (falls back to Nagoya Station if indoors)
  - Live Nagoya SRT bus tracking via public ODPT GTFS-RT (`VehiclePositions`) over HTTPS/TLS
- **Compact Footprint (`nrf9151dk/nrf9151/ns`)**:
  - Dynamic 4-color vector SRT map eliminates large static bitmaps: **FLASH ~181 KB (17.8%)**, **RAM ~99 KB (46.9%)**

---

## 🛠️ Hardware Wiring

> [!CAUTION]
> **Power the Open-EP PIXPAPER-213-C from 3.3V ONLY — never connect it to 5V.**  
> Use **Board Configurator** in nRF Connect for Desktop to set `VDD_GPIO` on the nRF9151-DK to **3.3V** before connecting the panel.

| PIXPAPER-213-C Pin | Signal | nRF9151-DK Pin | Notes |
|---|---|---|---|
| **3.3V** | Power | **VDD (3.3V)** | P5 header (**3.3V only, never 5V**) |
| **GND** | Ground | **GND** | P5 header |
| **MOSI** | SPI DIN | **`D11` (`P0.11`)** | Bit-banged SPI Mode 0 |
| **SCK** | SPI CLK | **`D13` (`P0.13`)** | Bit-banged SPI Mode 0 |
| **CS#** | Chip Select | **`D10` (`P0.10`)** | Active Low |
| **DC#** | Data / Command | **`D2` (`P0.02`)** | Zero conflict with `LED4` (`P0.05`) |
| **RST#** | Hardware Reset | **`D6` (`P0.06`)** | Active Low |
| **BUSY** | Busy Output | **`D7` (`P0.07`)** | **Idle = HIGH / Busy = LOW** |

Pin assignments live in `boards/nrf9151dk_nrf9151_ns.overlay` (`zephyr,user` node), with `&spi3` disabled so bit-banged GPIOs own `P0.10`/`P0.11`/`P0.13`.

---

## 📌 Button (SW) & LED Controls

| Input | Pin | View | 4-Color Highlights |
|---|---|---|---|
| **Button 1 (SW1)** | `P0.08` | **Nearest Rail/Subway Departure Card** | Black header, **Red** next train (time turns Red when ≤5 min), **Yellow** 2nd train & `GPS:OK` badge |
| **Button 2 (SW2)** | `P0.09` | **6-Hour Focused Timetable** | **Yellow** current hour row, **Red** next departure minute + underline. Press repeatedly to cycle 4 pages (`NOW` → `05-10` → `11-16` → `18-23`) |
| **Button 3 (SW3)** | `P0.18` | **Nearest SRT Bus Departure Card** | **Red** header for instant distinction from rail mode |
| **Button 4 (SW4)** | `P0.19` | **4-Color Vector SRT Route Map** | Yellow/Black routes, nearest stop in **Red**, live ODPT GTFS-RT `[BUS]` pins in **Red/Yellow** |
| **SW3 + SW4 Chord** | `P0.18`+`P0.19` | **SRT Service Status Monitor** | **Yellow** banner when on time; **Red** banner on delay |
| **SW1 + SW2 Hold (1.2 s)** | `P0.08`+`P0.09` | **Nagoya Station GPS Simulation** | Simulates a GNSS fix at Nagoya Station (`35.1709, 136.8815`) for indoor testing |

- **LEDs**: During refresh (~15–25 s), the mode LED + **`LED4`** stay ON. In standby, **`LED1`–`LED4`** all stay ON once GNSS fix is acquired.

---

## 💻 Build & Flash

### Prerequisites
- **Nordic nRF Connect SDK** (tested with `v3.2.4` / Zephyr `4.2.99`)
- **nRF Command Line Tools** (`nrfjprog`) or `west flash`

### Standard `west` Build
```bash
west build -p always -b nrf9151dk/nrf9151/ns .
west flash
```

### Portable Helper Script (Windows / Non-ASCII Paths)
```powershell
python scripts/build.py
nrfjprog --program build/merged.hex --sectorerase --reset --verify
```
*(Set `NCS_ROOT` and `NCS_TOOLCHAIN_ROOT` environment variables if your nRF Connect SDK is installed outside `C:\ncs`.)*

### Regenerating Japanese Bitmap Font (Optional)
```bash
python scripts/generate_font.py --font path/to/DotGothic16-Regular.ttf
```

---

## 📁 Repository Layout

```text
.
├── LICENSE                         # Apache License 2.0
├── THIRD_PARTY_LICENSES.md         # Open-EP, DotGothic16 (SIL OFL 1.1), ODPT & Zephyr notices
├── README.md / README_jp.md        # English & Japanese documentation
├── CMakeLists.txt / Kconfig / prj.conf
├── assets/
│   └── demo_3x.gif                 # 3x speed hardware demo animation
├── boards/
│   ├── nrf9151dk_nrf9151_ns.conf
│   └── nrf9151dk_nrf9151_ns.overlay
├── cert/
│   └── odpt_root_ca.pem            # Public Root CA for api-public.odpt.org
├── scripts/
│   ├── build.py                    # Portable build helper
│   └── generate_font.py            # Open-source 16x16 JP bitmap font generator
└── src/
    ├── main.c
    ├── epaper_213c.c / .h          # Open-EP PIXPAPER-213-C 4-color driver
    ├── station_timetable.c / .h    # 250x122 4-color UI & vector SRT map
    ├── station_finder.c / .h       # Nagoya station/stop database
    ├── odpt_service.c / .h         # ODPT GTFS-RT live vehicle tracking
    ├── gnss_service.c / .h         # Hardware GNSS thread
    ├── time_service.c / .h         # LTE-M NITZ & GNSS JST time service
    └── font_japanese.c / .h        # 16x16 JP glyphs (DotGothic16, SIL OFL 1.1)
```

---

## 📄 License & Attributions

- Firmware source code: **Apache License 2.0** ([LICENSE](LICENSE))
- Panel driver reference: **[Open-EP](https://github.com/open-ep/pixpaper-213-c)** (`open-ep/zephyr-user-space-examples`, Apache-2.0)
- Japanese bitmap glyphs: **DotGothic16** (SIL Open Font License 1.1)
- Transit open data: **Public Transportation Open Data Center (ODPT)** — accuracy/completeness is not guaranteed; do not contact transit operators directly regarding displayed data. See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for full details.
