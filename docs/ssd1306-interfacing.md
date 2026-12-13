# SSD1306 OLED Controller: Interfacing Rundown

A learning reference on how to communicate with, initialise, and draw on a display driven by the Solomon Systech **SSD1306** OLED controller. The treatment is library-independent: it describes what goes over the wire and why, so that any driver (your own, Adafruit's, U8g2, or a bit-banged one) can be understood in terms of the same primitives.

Target board for platform notes: **Arduino Giga R1 WiFi** (STM32H747, mbed-based core, 3.3 V I/O).

This document builds on [`i2c-and-bit-banging.md`](i2c-and-bit-banging.md). The I²C protocol itself (START/STOP, ACK, addressing, pull-ups, bit-banging, bus recovery) is covered there and is not repeated. Its Section 13 is a short SSD1306 worked example; this document is the full treatment and refers back to it where relevant.

Pseudocode is used instead of compilable code. It shows structure and ordering and is not intended to be pasted into a sketch.

Items marked **[unverified]** are drawn from common practice, vendor libraries, or secondary sources rather than from a statement I could confirm in the SSD1306 datasheet. Check them on your hardware before relying on them.

---

## Contents

1. [Primary references](#1-primary-references)
2. [Controller overview](#2-controller-overview)
3. [Module anatomy: chip versus breakout board](#3-module-anatomy-chip-versus-breakout-board)
4. [Selecting the interface](#4-selecting-the-interface)
5. [The I²C interface](#5-the-i2c-interface)
6. [The SPI interfaces](#6-the-spi-interfaces)
7. [Display memory (GDDRAM)](#7-display-memory-gddram)
8. [Addressing modes](#8-addressing-modes)
9. [Command set by category](#9-command-set-by-category)
10. [Power, the charge pump, and power sequencing](#10-power-the-charge-pump-and-power-sequencing)
11. [Initialisation sequence with rationale](#11-initialisation-sequence-with-rationale)
12. [Drawing: framebuffer, pixels, and text](#12-drawing-framebuffer-pixels-and-text)
13. [Transferring the framebuffer efficiently](#13-transferring-the-framebuffer-efficiently)
14. [Hardware scrolling](#14-hardware-scrolling)
15. [Frame rate and timing](#15-frame-rate-and-timing)
16. [Platform notes: Arduino Giga R1](#16-platform-notes-arduino-giga-r1)
17. [Common pitfalls and diagnosis](#17-common-pitfalls-and-diagnosis)
18. [Summary checklist](#18-summary-checklist)

---

## 1. Primary references

| Document | Purpose |
|---|---|
| [Solomon Systech SSD1306 datasheet, Rev 1.1 (Adafruit mirror)](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf) | The authoritative source for this document: interface selection, timing, command table, GDDRAM layout, and the charge-pump application note appended at the end. Section numbers below refer to this revision. |
| [Sino Wealth SH1106 datasheet (mirror)](https://shop-archive.boxtec.ch/pub/diverse/SH1106.pdf) | The controller most often confused with the SSD1306 (Section 17.3). Mirror link; Sino Wealth does not host it publicly. |
| [`i2c-and-bit-banging.md`](i2c-and-bit-banging.md) | Companion document: I²C protocol, electrical layer, bit-banging, Giga platform notes. |
| [Arduino Giga R1 WiFi documentation](https://docs.arduino.cc/hardware/giga-r1-wifi/) | Board pinout, I²C and SPI pin assignments. |

---

## 2. Controller overview

The SSD1306 is a single-chip CMOS driver and controller for monochrome (single-colour) passive-matrix OLED panels. Its main blocks are:

| Block | Function |
|---|---|
| **MCU interface** | Receives commands and data over one of five selectable buses: 8-bit 6800 parallel, 8-bit 8080 parallel, 3-wire SPI, 4-wire SPI, or I²C. |
| **Command decoder** | Interprets command bytes and updates internal configuration registers. |
| **GDDRAM** (Graphic Display Data RAM) | $128 \times 64 = 8192$ bits $= 1024$ bytes of display memory. One bit per pixel. |
| **Display timing generator and oscillator** | Generates the row-scanning clock (DCLK) from an internal RC oscillator. |
| **128 segment drivers (SEG0 to SEG127)** | Column drivers; current sources that feed the OLED pixels. |
| **64 common drivers (COM0 to COM63)** | Row drivers; select one row at a time during scanning. |
| **Contrast / current control** | 256-step segment output current control. |
| **Charge pump** | Internal DC-DC converter that generates the high panel voltage $V_{CC}$ (about 7.5 V) from a low supply. |

### 2.1 How a passive-matrix OLED is driven

The panel is a grid of OLED pixels at the intersections of column (segment) and row (common) electrodes. The controller **multiplexes** the rows: it selects one COM line at a time and drives all 128 segment lines with that row's data, then moves to the next row. Each row is lit only for a fraction $1/\text{MUX}$ of each frame, where MUX is the multiplex ratio (64 for a 64-row panel). Persistence of vision makes the image appear continuous.

Two consequences matter for interfacing:

- The controller refreshes the panel **autonomously** from GDDRAM. The host only writes to GDDRAM when the image changes; nothing needs to be sent to keep the image displayed.
- The multiplex ratio and the way COM lines are physically routed to the glass are properties of the **panel**, not the controller. The host must configure them to match (Section 9.4). This is why the same chip needs different initialisation values for 128×64 and 128×32 modules.

### 2.2 Supply rails

| Rail | Range (datasheet) | Purpose |
|---|---|---|
| $V_{DD}$ | 1.65 V to 3.3 V | Logic supply. |
| $V_{BAT}$ | 3.3 V to 4.2 V | Charge-pump input, when the internal pump is used. |
| $V_{CC}$ | 7 V to 15 V | Panel drive voltage. Supplied externally, or generated by the charge pump (about 7.5 V). |

The datasheet also requires $V_{DD} \le V_{BAT}$ when the charge pump is used. In the main pin table $V_{BAT}$ is described as reserved and tied to $V_{DD}$; the charge-pump application note at the end of the datasheet is what gives it its 3.3 V to 4.2 V role. On a typical breakout board this is all handled for you (Section 3).

---

## 3. Module anatomy: chip versus breakout board

Almost nobody wires a bare SSD1306. It is a chip-on-glass or chip-on-film die bonded to the panel, and hobby modules put it on a small PCB together with:

- A **3.3 V regulator**, so the module's `VCC` pin usually accepts 3.3 V to 5 V **[unverified: depends on module; check for a regulator]**.
- **Pull-up resistors** on SDA and SCL (I²C modules), often to the module's `VCC` input. See [`i2c-and-bit-banging.md` §12.1](i2c-and-bit-banging.md#121-voltage): if the pull-ups connect to the module's input and you feed it 5 V, the Giga's 3.3 V I/O will see 5 V. Power the module from 3.3 V.
- The **charge-pump capacitors** (Section 10.2), so the internal pump can be used.
- An **RC reset circuit** on `RES#` (4-pin I²C modules), or a `RST` pin brought out (SPI and some I²C modules).
- Strapping of the **BS[2:0]** interface-select pins (Section 4), and often a solder jumper or resistor that selects the I²C address (SA0) or the bus type.

Consequently, the module's pin labels (`VCC`, `GND`, `SCL`, `SDA`, or `D0`, `D1`, `DC`, `CS`, `RES`) describe the module, not the chip's own pin names. When this document refers to chip pins (for example `D/C#` or `RES#`), it notes the usual module label.

---

## 4. Selecting the interface

The bus is fixed in hardware by the three bus-select pins BS[2:0] (datasheet Table 7-1). The controller does not auto-detect.

| Interface | BS0 | BS1 | BS2 |
|---|---|---|---|
| I²C | 0 | 1 | 0 |
| 3-wire SPI | 1 | 0 | 0 |
| 4-wire SPI | 0 | 0 | 0 |
| 8-bit 8080 parallel | 0 | 1 | 1 |
| 8-bit 6800 parallel | 0 | 0 | 1 |

On a module these are strapped by the manufacturer. A module sold as "I²C" is I²C. Some "SPI/I²C" modules have resistors that must be moved to switch modes; consult the module's own documentation.

The parallel interfaces are not discussed further: they need 11 or more pins and are rarely used with small modules. They are the only interfaces that can **read** from the controller.

---

## 5. The I²C interface

### 5.1 Pin mapping (datasheet §8.1.5)

| Chip pin | I²C role | Module label |
|---|---|---|
| D0 | SCL (clock input) | `SCL` |
| D1 | SDA<sub>IN</sub> (data input) | `SDA` |
| D2 | SDA<sub>OUT</sub> (acknowledge output) | `SDA` (tied to D1 on the module) |
| D/C# | SA0 (address select bit) | address jumper or resistor |
| CS# | Unused; tied low | none |
| RES# | Reset (active low) | `RST`, or an onboard RC circuit |

The SSD1306 splits SDA into separate input and output pins. They must be tied together for the master to see the ACK; modules always do this. If you ever see an SSD1306 that receives correctly but never ACKs, a missing D1–D2 connection is one cause.

### 5.2 Slave address

The address byte is

$$
0\;1\;1\;1\;1\;0\;SA0\;R/\overline{W}
$$

so the 7-bit address is `0x3C` (SA0 = 0) or `0x3D` (SA0 = 1). Modules often print the 8-bit write form instead: `0x78` corresponds to `0x3C` and `0x7A` to `0x3D`. Arduino's `Wire` wants the 7-bit form. See [`i2c-and-bit-banging.md` §6.1](i2c-and-bit-banging.md#61-7-bit-addressing) for the 7-bit versus 8-bit notation issue.

Having two addresses means at most two SSD1306s can share one I²C bus. For more, use a second bus (the Giga has three) or an I²C multiplexer.

### 5.3 Write-only operation

The datasheet states that **read mode is not available** in I²C mode. The controller still ACKs every byte, so the master can detect its presence, but neither GDDRAM nor the status register can be read back. Two consequences:

1. Every transaction is a master write ([`i2c-and-bit-banging.md` §7.1](i2c-and-bit-banging.md#71-master-write)).
2. Read-modify-write of pixels is impossible on the display side. To change one pixel without disturbing its seven neighbours in the same byte, the host must already know the byte's current value. This is the fundamental reason drivers keep a **framebuffer** in microcontroller RAM (Section 12).

### 5.4 The control byte

After the address byte, the controller expects a **control byte** that states how to interpret what follows:

$$
\text{control byte} = Co \;\; D/\overline{C} \;\; 0\;0\;0\;0\;0\;0
$$

- $Co$ (continuation bit): $0$ means that every remaining byte in this transaction is of the type given by $D/\overline{C}$, until STOP. $1$ means that only one byte of that type follows, and then another control byte is expected.
- $D/\overline{C}$ (data/command select): $0$ means command bytes; $1$ means GDDRAM data bytes.

| Control byte | $Co$ | $D/\overline{C}$ | Meaning |
|---|---|---|---|
| `0x00` | 0 | 0 | Command stream until STOP |
| `0x40` | 0 | 1 | Data stream until STOP |
| `0x80` | 1 | 0 | One command byte, then another control byte |
| `0xC0` | 1 | 1 | One data byte, then another control byte |

$D/\overline{C}$ in the control byte replaces the dedicated D/C# pin used in SPI mode (in I²C mode that pin has become SA0).

**Command arguments are commands too.** A multi-byte command such as `81h` (set contrast) followed by its argument is sent as two consecutive bytes in a command stream. The argument is not sent as "data". Sending an argument under `0x40` would write it into GDDRAM instead.

The four control-byte forms on the wire:

```
command stream:   S | 0x3C+W | A | 0x00 | A | cmd | A | arg | A | cmd | A ... | P
data stream:      S | 0x3C+W | A | 0x40 | A | byte | A | byte | A | byte | A ... | P
mixed, Co = 1:    S | 0x3C+W | A | 0x80 | A | cmd | A | 0xC0 | A | byte | A | 0x40 | A | byte ... | P
```

The mixed form allows a command and some data in one transaction. It is legal but rarely worth the complexity. Most drivers use separate `0x00` and `0x40` transactions.

### 5.5 Clock speed

The datasheet's I²C timing table gives a minimum clock cycle time $t_{cycle} = 2.5\ \mu\text{s}$, that is

$$
f_{SCL(\max)} = \frac{1}{2.5\ \mu\text{s}} = 400\ \text{kHz}
$$

which is Fast mode. Other parameters match the Fast-mode values in [`i2c-and-bit-banging.md` §9.2](i2c-and-bit-banging.md#92-timing-parameters-um10204-table-10) (for example $t_{HSTART} \ge 0.6\ \mu\text{s}$, $t_{IDLE} \ge 1.3\ \mu\text{s}$, rise and fall times $\le 300\ \text{ns}$).

Many modules work at 800 kHz to 1 MHz in practice **[unverified; outside specification]**. Treat this as an experiment and keep 400 kHz as the dependable setting.

---

## 6. The SPI interfaces

SPI is the faster alternative when pins are available. The datasheet gives $t_{cycle} \ge 100\ \text{ns}$ for both serial modes, so

$$
f_{SCLK(\max)} = 10\ \text{MHz}
$$

which is 25 times the I²C maximum, with no per-byte acknowledge or address overhead.

### 6.1 4-wire SPI (the common one)

| Chip pin | Role | Typical module label |
|---|---|---|
| D0 | SCLK | `D0`, `SCK`, `CLK` |
| D1 | SDIN (MOSI) | `D1`, `MOSI`, `SDA` (misleadingly) |
| D2 | Not used; leave unconnected | — |
| D/C# | Data/command select | `DC` |
| CS# | Chip select, active low | `CS` |
| RES# | Reset, active low | `RES`, `RST` |

Behaviour:

- Data is shifted in **MSB first** and sampled on the **rising edge** of SCLK. This corresponds to SPI mode 0 (CPOL = 0, CPHA = 0). Mode 3 also samples on the rising edge and is widely reported to work too **[mode 3 unverified]**.
- The D/C# pin is sampled with the **eighth bit** of each byte: low means the byte is a command (or command argument), high means it is GDDRAM data. It plays the role of $D/\overline{C}$ in the I²C control byte, but no control byte is sent.
- CS# must be low for the controller to accept clocks. It may stay low across many bytes.
- Write-only: there is no MISO line in serial mode.

```
spi_command(bytes[]):
    DC  <- LOW
    CS  <- LOW
    for b in bytes: spi_transfer(b)
    CS  <- HIGH

spi_data(bytes[]):
    DC  <- HIGH
    CS  <- LOW
    for b in bytes: spi_transfer(b)
    CS  <- HIGH
```

### 6.2 3-wire SPI

The D/C# pin is removed and each transfer becomes **9 bits**: the first bit is the D/C# flag, followed by the 8 data bits. This saves a pin but is awkward on microcontrollers whose SPI API works in 8-bit units, including Arduino's `SPI` library. It is usually implemented by bit-banging or by packing 8 nine-bit words into 9 bytes. It is rarely worth the trouble on a Giga, which has pins to spare.

### 6.3 I²C or SPI?

| | I²C | 4-wire SPI |
|---|---|---|
| Signal wires | 2 (shared bus) | 4 to 5 (SCLK, MOSI, DC, CS, often RES) |
| Maximum clock | 400 kHz | 10 MHz |
| Full 1 KiB frame (ideal) | about 23 ms | about 0.8 ms |
| Several devices | Shared by address (two SSD1306 addresses) | One CS line per device |
| Typical use | Status displays, low pin count | Animation, high refresh rate |

The SPI figure is $1024 \times 8 / 10^{7}\ \text{s} \approx 0.82\ \text{ms}$. The I²C figure is derived in Section 13.2.

---

## 7. Display memory (GDDRAM)

### 7.1 Organisation

GDDRAM is 1024 bytes arranged as **8 pages** (PAGE0 to PAGE7) of **128 columns** (SEG0 to SEG127). Each byte is a vertical strip of 8 pixels in one column:

```
            column 0   column 1   ...   column 127
PAGE0  ->   [byte 0]   [byte 1]   ...   [byte 127]      rows 0..7
PAGE1  ->   [byte 128] [byte 129] ...   [byte 255]      rows 8..15
  ...
PAGE7  ->   [byte 896] [byte 897] ...   [byte 1023]     rows 56..63

Within one byte (one column of one page):
    bit 0 (LSB)  -> top row of the page
    ...
    bit 7 (MSB)  -> bottom row of the page
```

For a pixel at $(x, y)$ with origin at the top-left:

$$
\text{page} = \left\lfloor \frac{y}{8} \right\rfloor, \qquad
\text{index} = 128 \cdot \text{page} + x, \qquad
\text{bit} = y \bmod 8
$$

This "vertical byte" format is the most important difference from most framebuffer formats you may know, where a byte holds 8 horizontally adjacent pixels. It affects font layout (Section 12.3) and bitmap conversion tools: when converting images, select a "vertical, LSB at top" or "SSD1306/page" output format.

### 7.2 What "top", "left", and "bit 0" depend on

The mapping above holds after the orientation commands most modules need (`A1` and `C8`, Section 9.4). The mapping from RAM to glass is:

- **Column to segment:** `A0` maps column 0 to SEG0; `A1` maps column 127 to SEG0 (horizontal mirror).
- **Row to COM:** `C0` scans COM0 to COM[N−1]; `C8` scans in reverse (vertical mirror).
- **Start line and offset:** `40h`–`7Fh` and `D3h` rotate which RAM row appears on which COM line (Section 9.4).

Which combination produces an upright image depends on how the panel was mounted on the module. If the image is mirrored or inverted, toggle one of the two commands. Do not attempt to correct it by rearranging the framebuffer.

### 7.3 Smaller panels

The controller always contains 1024 bytes of GDDRAM, regardless of how many rows or columns the panel actually has.

- **128×32:** multiplex ratio 32, so only 4 pages are scanned (PAGE0 to PAGE3; a 512-byte framebuffer suffices). Writing the other 4 pages is harmless but wastes time.
- **64×48, 72×40, 64×32 and similar:** the panel is connected to a subset of segments and rows. The visible area therefore starts at a non-zero column. Common values are a column offset of 32 for 64×48 and 28 for 72×40 **[unverified; module-dependent]**. Find the offset in the module vendor's example code or by experiment.

---

## 8. Addressing modes

Command `20h` selects how the internal column and page pointers advance after each GDDRAM data byte (datasheet §10.1.3).

| `20h` argument | Mode | Pointer behaviour |
|---|---|---|
| `0x00` | Horizontal | Column increments; at the end column it returns to the start column and the page increments. At the end page it returns to the start page. |
| `0x01` | Vertical | Page increments; at the end page it returns to the start page and the column increments. At the end column it returns to the start column. |
| `0x02` | Page (reset default) | Column increments; at the end column it returns to the start column. **The page does not change.** |

### 8.1 Page addressing mode

The window is the whole of one page. The position is set with three single-byte commands:

| Command | Meaning |
|---|---|
| `B0h` to `B7h` | Page start address (page = low 3 bits) |
| `00h` to `0Fh` | Lower nibble of the column start address |
| `10h` to `1Fh` | Upper nibble of the column start address |

```
set_position_page_mode(page, col):
    command_stream([0xB0 | page,
                    0x00 | (col & 0x0F),
                    0x10 | (col >> 4)])
```

To write a full frame, repeat "set position, write 128 bytes" for each page. This mode is universal: it also exists on the SH1106, which has **no** horizontal or vertical mode (Section 17.3). A driver written against page mode works on both controllers with only a column offset change.

### 8.2 Horizontal and vertical addressing modes

The window is a rectangle set by two triple-byte commands:

| Command | Arguments | Reset values |
|---|---|---|
| `21h` column address | start column, end column (0 to 127) | 0, 127 |
| `22h` page address | start page, end page (0 to 7) | 0, 7 |

Within the window the pointers advance and wrap automatically, so a rectangular region is updated with one "set window" command stream followed by one continuous data stream. In horizontal mode, writing exactly $(\text{cols}) \times (\text{pages})$ bytes fills the window row of pages by row of pages, which matches the natural layout of a framebuffer.

```
write_region(col0, col1, page0, page1, bytes[]):
    command_stream([0x21, col0, col1, 0x22, page0, page1])
    data_stream(bytes)
    // bytes = for each page p in page0..page1:
    //             framebuffer[p*128 + col0 .. p*128 + col1]
```

Vertical mode is occasionally useful for column-oriented data such as scrolling graphs, where each new sample is one column spanning all pages.

**The `21h`/`22h` window is ignored in page mode**, and the `B0h`/`00h`/`10h` commands are intended for page mode. Mixing them is a common source of confusion. Pick one mode and use its matching commands.

---

## 9. Command set by category

All commands are sent as command bytes (control byte `0x00` on I²C, D/C# low on SPI). Arguments follow immediately in the same stream. Bracketed values are reset defaults. Section references are to datasheet §9 (command table) and §10 (command descriptions).

### 9.1 Fundamental commands

| Command | Bytes | Meaning |
|---|---|---|
| Set contrast | `81h`, A[7:0] | Segment current, 256 steps [`7Fh`]. Higher is brighter and ages the panel faster. |
| Entire display on | `A4h` / `A5h` | `A4h`: output follows GDDRAM [reset]. `A5h`: all pixels on regardless of RAM. GDDRAM is unchanged. |
| Normal / inverse | `A6h` / `A7h` | `A6h`: bit 1 = pixel on [reset]. `A7h`: bit 0 = pixel on. |
| Display off / on | `AEh` / `AFh` | `AEh`: sleep mode, panel dark [reset]. `AFh`: normal operation. GDDRAM and settings are retained in sleep. |

`A5h` is a useful diagnostic: it lights every pixel without any GDDRAM writes, so it separates "the panel and power are working" from "my data path is broken".

### 9.2 Addressing setting commands

| Command | Bytes | Meaning |
|---|---|---|
| Lower column start (page mode) | `00h`–`0Fh` | Low nibble of column pointer |
| Higher column start (page mode) | `10h`–`1Fh` | High nibble of column pointer |
| Memory addressing mode | `20h`, A[1:0] | `00` horizontal, `01` vertical, `10` page [reset], `11` invalid |
| Column address | `21h`, A[6:0], B[6:0] | Window start and end column [0, 127]; horizontal and vertical modes |
| Page address | `22h`, A[2:0], B[2:0] | Window start and end page [0, 7]; horizontal and vertical modes |
| Page start (page mode) | `B0h`–`B7h` | Page pointer |

### 9.3 Scrolling commands

| Command | Bytes | Meaning |
|---|---|---|
| Continuous horizontal scroll | `26h` (right) / `27h` (left), then 6 bytes | Scroll a band of pages horizontally |
| Continuous vertical and horizontal scroll | `29h` (right) / `2Ah` (left), then 5 bytes | Diagonal scroll |
| Deactivate scroll | `2Eh` | Stop scrolling |
| Activate scroll | `2Fh` | Start scrolling with the last configured parameters |
| Set vertical scroll area | `A3h`, A[5:0], B[6:0] | Rows fixed at top, rows in the scrolling area |

Details are in Section 14.

### 9.4 Hardware configuration (panel resolution and layout)

These must match the physical panel. They are the commands most often set wrongly.

| Command | Bytes | Meaning |
|---|---|---|
| Display start line | `40h`–`7Fh` | RAM row (0 to 63) that is displayed on the first scanned row [`40h`, row 0] |
| Segment remap | `A0h` / `A1h` | Column 0 to SEG0 [reset] / column 127 to SEG0 |
| Multiplex ratio | `A8h`, A[5:0] | Number of scanned rows minus one: 15 to 63, giving 16 to 64 MUX [`3Fh`] |
| COM output scan direction | `C0h` / `C8h` | COM0 to COM[N−1] [reset] / COM[N−1] to COM0 |
| Display offset | `D3h`, A[5:0] | Vertical shift of the COM mapping, 0 to 63 [0] |
| COM pins hardware configuration | `DAh`, A[5:4] | See below [`12h`] |

**The `DAh` argument** is `0b00XY0010`, where:

- $X$ = A[5]: COM left/right remap. 0 = disabled [reset], 1 = enabled.
- $Y$ = A[4]: 0 = **sequential** COM pin configuration, 1 = **alternative** (interleaved) configuration [reset].

The COM pins exit the chip on two sides, and a panel manufacturer may route them to the rows of the glass either one side after the other (sequential) or alternating between the two sides (alternative). The setting must match the routing of the glass, which the host cannot detect. Commonly used values:

| Panel | `A8h` argument | `DAh` argument |
|---|---|---|
| 128×64 | `3Fh` (64 MUX) | `12h` (alternative, no remap) |
| 128×32 | `1Fh` (32 MUX) | `02h` (sequential, no remap) |

These are the de facto values for the common modules, as used by most open-source drivers. The datasheet's own application-note example uses `DAh, 02h` with 64 MUX, which would be wrong for most 128×64 modules. This illustrates that the value is a property of the panel, not the controller. If a 128×64 display shows every other line, or the image appears stretched and repeated, `DAh` is the first thing to change.

**Start line versus offset.** Both shift the image vertically, by different mechanisms:

- `40h | n` changes which **RAM row** is fed to the first scanned row. Stepping it from 0 to 63 produces a vertical scroll through RAM without rewriting it.
- `D3h, n` changes which **COM line** is treated as the first, shifting the physical scan position.

For a full-height panel either can be used for a wrap-around shift. With reduced MUX (for example 128×32) they behave differently. Leave both at 0 unless you know you need them.

**Remap timing.** The datasheet notes that the segment remap (`A0h`/`A1h`) affects only **subsequently written** data: existing GDDRAM contents are not re-mapped. The COM scan direction (`C0h`/`C8h`) takes effect immediately. Set orientation in the initialisation sequence, before writing any image data.

### 9.5 Timing and driving scheme

| Command | Bytes | Meaning |
|---|---|---|
| Display clock divide ratio / oscillator frequency | `D5h`, A[7:0] | A[3:0] = divide ratio $D - 1$ [0, so $D = 1$]; A[7:4] = oscillator frequency setting [`1000b`]. Reset argument `80h`. |
| Pre-charge period | `D9h`, A[7:0] | A[3:0] = phase 1 period, A[7:4] = phase 2 period, each 1 to 15 DCLKs [2 and 2, so `22h`] |
| V<sub>COMH</sub> deselect level | `DBh`, A[6:4] | `00h` ≈ $0.65\,V_{CC}$, `20h` ≈ $0.77\,V_{CC}$ [reset], `30h` ≈ $0.83\,V_{CC}$ |
| No operation | `E3h` | Does nothing; useful as padding |

**Pre-charge.** Each OLED pixel is effectively a capacitor that must be charged before the segment current source can light it. Phase 1 discharges the previous state; phase 2 pre-charges the pixel towards its operating voltage. Longer phases improve uniformity and brightness at the cost of frame rate (Section 15). Drivers typically use `F1h` with the internal charge pump and `22h` with an external $V_{CC}$ **[convention from vendor drivers, not a datasheet requirement]**.

**V<sub>COMH</sub>.** Many drivers send `DBh, 40h`, which is not one of the three values listed in the command description **[unverified; it appears to work and is widely copied, but its effect is undocumented]**. If you want to stay within the documented values, use `20h` or `30h`.

### 9.6 Charge pump

| Command | Bytes | Meaning |
|---|---|---|
| Charge pump setting | `8Dh`, A[7:0] | `14h`: enable the pump (takes effect at display on). `10h`: disable [reset]. Bit A[2] is the enable. |

This command is documented in the charge-pump application note appended to the datasheet, not in the main command table. Section 10 explains why it matters.

### 9.7 Later-revision commands

Some newer revisions of the SSD1306 datasheet add commands such as fade-out/blinking (`23h`) and zoom-in (`D6h`). They are **not** in Rev 1.1, which is the revision linked above, and I could not confirm which silicon supports them **[unverified]**. Avoid them for portable code.

---

## 10. Power, the charge pump, and power sequencing

### 10.1 Why a charge pump

OLED pixels need a drive voltage well above logic levels: $V_{CC}$ must be between 7 V and 15 V. A module powered from 3.3 V therefore either has an external boost converter, or (the usual case for SSD1306 modules) uses the controller's **internal charge pump**, which uses switched capacitors to generate about 7.5 V from $V_{BAT}$.

The pump is **disabled at reset**. If it is not enabled, $V_{CC}$ is never generated and the panel stays dark, even though the controller ACKs every byte and accepts all commands. This is the single most common cause of "it ACKs but nothing shows".

### 10.2 External components

The charge-pump application note shows two flying capacitors (between C1P/C1N and C2P/C2N, 2.2 µF in the example) and 1.0 µF decoupling on the supply and $V_{CC}$ pins. The datasheet presents these as recommended example values. On modules they are already fitted.

### 10.3 Power-on sequence (datasheet §8.9 and the application note)

```
power_on():
    apply VDD (and VBAT); wait until stable
    RES# <- LOW;  wait >= 3 µs
    RES# <- HIGH; wait >= 3 µs
    send initialisation commands with the display off (Section 11)
    // internal pump: 8Dh,14h must come before AFh
    // external VCC: switch VCC on here instead and wait until stable
    send AFh (display on)
    // segments and commons begin to drive about 100 ms after AFh
```

```
power_off():
    send AEh (display off)
    // internal pump: optionally 8Dh,10h to disable it
    // external VCC: switch VCC off; wait about 100 ms
    remove VDD
```

**The reset pin.** On modules that bring out `RST`, it must be driven: left floating, the controller can stay in reset or start in an undefined state. Drive it from a GPIO with the pulse above, or tie it high through a resistor with a capacitor to ground for a power-on reset. Four-pin I²C modules include such an RC circuit.

The 100 ms after `AFh` is the time the datasheet allows for the panel drive to start. Commands and data can still be sent during this interval; it is only the light output that lags.

### 10.4 Sleep

`AEh` puts the controller to sleep. GDDRAM is retained, so `AFh` restores the previous image without a redraw. With the internal pump, sleep plus pump-off is the low-power state. The datasheet's sleep-current figures are in its DC characteristics table.

---

## 11. Initialisation sequence with rationale

The sequence below is for a **128×64 module with internal charge pump**, in the order most drivers use. The order is not strictly mandated: apart from `AEh` first and `AFh` last (with `8Dh` before it), configuration commands may be sent in any order while the display is off. Values in the "128×32" column replace those to the left for 32-row modules.

| # | Bytes | 128×32 | Command | Rationale |
|---|---|---|---|---|
| 1 | `AE` | | Display off | Avoid showing garbage or partial configuration while setting up. |
| 2 | `D5 80` | | Clock divide / oscillator | Reset value. Sent explicitly so the driver is correct even after a warm restart without a hardware reset. |
| 3 | `A8 3F` | `A8 1F` | Multiplex ratio | Number of rows in the panel, minus one. |
| 4 | `D3 00` | | Display offset | No vertical shift. |
| 5 | `40` | | Start line 0 | RAM row 0 at the top. |
| 6 | `8D 14` | | Charge pump on | Generate $V_{CC}$ internally (Section 10). Use `8D 10` for a module with external $V_{CC}$. |
| 7 | `20 00` | | Horizontal addressing mode | Allows a full frame in one data stream (Section 8.2). |
| 8 | `A1` | | Segment remap | Orientation for the usual module mounting. |
| 9 | `C8` | | COM scan reversed | Orientation; with `A1` this rotates the reset orientation by 180°. |
| 10 | `DA 12` | `DA 02` | COM pin configuration | Must match the glass routing (Section 9.4). |
| 11 | `81 CF` | `81 8F` | Contrast | Brightness preference. Values are from vendor drivers **[module-dependent]**. |
| 12 | `D9 F1` | | Pre-charge | Phase 1 = 1, phase 2 = 15 DCLKs; common choice with the internal pump. |
| 13 | `DB 40` | | V<sub>COMH</sub> | Widely used; see the note in Section 9.5. `DB 20` or `DB 30` are the documented alternatives. |
| 14 | `A4` | | Display follows RAM | Exits `A5` all-on mode if it was set before a warm restart. |
| 15 | `A6` | | Normal (non-inverted) | Same reason. |
| 16 | `2E` | | Deactivate scroll | A warm restart may leave scrolling active; GDDRAM writes during scrolling can be corrupted (Section 14). |
| 17 | *clear GDDRAM* | | Write 1024 zero bytes | RAM contents at power-on are undefined. Clear before turning the display on. |
| 18 | `AF` | | Display on | |

Several commands only restate reset values. That is deliberate: a microcontroller can reset (upload, brown-out, watchdog) without the display losing power, so the driver cannot assume the controller is in its reset state. Sending every setting explicitly makes the initialisation idempotent. Pulsing `RES#`, when it is wired, achieves the same.

All of steps 1 to 16 can go in a single `0x00` command stream on I²C, provided it fits the transmit buffer of the I²C library ([`i2c-and-bit-banging.md` §12.2](i2c-and-bit-banging.md#122-hardware-i2c-the-usual-choice)). Otherwise split it between commands, never between a command and its arguments.

```
display_init():
    if RES# is wired: pulse_reset()
    command_stream([0xAE, 0xD5,0x80, 0xA8,0x3F, 0xD3,0x00, 0x40,
                    0x8D,0x14, 0x20,0x00, 0xA1, 0xC8, 0xDA,0x12,
                    0x81,0xCF, 0xD9,0xF1, 0xDB,0x40, 0xA4, 0xA6, 0x2E])
    clear framebuffer
    flush whole framebuffer (Section 13)
    command_stream([0xAF])
```

---

## 12. Drawing: framebuffer, pixels, and text

### 12.1 Why a framebuffer

Because the controller cannot be read (Section 5.3) and each byte holds 8 pixels, the host keeps a copy of the image in its own RAM, draws into that copy, and transfers it (or the changed parts) to GDDRAM. On a 128×64 panel this is 1024 bytes, which is trivial for the Giga's 1 MB of internal SRAM.

The framebuffer's layout should match GDDRAM exactly (page-major, vertical bytes, LSB on top), so that flushing is a straight copy with no rearrangement.

```
framebuffer: byte array of WIDTH * (HEIGHT / 8)
// 128 * 8 = 1024 for 128×64; 128 * 4 = 512 for 128×32
```

### 12.2 Pixel operations

```
set_pixel(x, y, colour):
    if x < 0 or x >= WIDTH or y < 0 or y >= HEIGHT: return
    idx  = (y >> 3) * WIDTH + x
    mask = 1 << (y & 7)
    if colour == ON:     framebuffer[idx] |=  mask
    if colour == OFF:    framebuffer[idx] &= ~mask
    if colour == INVERT: framebuffer[idx] ^=  mask
    mark page (y >> 3) dirty for columns x..x   // optional, Section 13.3
```

The shift and mask forms are equivalent to the division and modulo of Section 7.1 for non-negative values, and are the idiomatic way to write it.

Bounds checking matters: without it, a line that runs off the edge writes into whatever follows the framebuffer in memory.

**Lines and shapes** are built from `set_pixel` using standard algorithms (Bresenham for lines, midpoint for circles). Two cases are worth optimising because the memory layout favours them:

- A **vertical** line within one page is a single OR of a contiguous bit mask into one byte. For a span of rows $y_0$ to $y_1$ in the same page, the mask is $\left(2^{\,y_1 - y_0 + 1} - 1\right) \ll (y_0 \bmod 8)$.
- A **horizontal** line touches one byte per column, all in the same page, with the same mask.

### 12.3 Text

The controller has no character generator; text is drawn as bitmaps from a font table stored in the host's flash.

A classic small font is 5×7 pixels per glyph in a 6×8 cell (one blank column for spacing, one blank row below). If the font is stored **column-major with LSB at the top**, each glyph column is one byte, in exactly the format GDDRAM uses:

```
font_5x7[c] = 5 bytes, one per column; bit 0 = top row
```

**Page-aligned text** ($y$ a multiple of 8). Each glyph column copies directly into one framebuffer byte. This is fast and is why character-based "terminal" drivers place text on 8 lines of 21 characters ($\lfloor 128/6 \rfloor = 21$):

```
draw_char_aligned(col, page, c):
    for i from 0 to 4:
        framebuffer[page * WIDTH + col + i] = font_5x7[c][i]
    framebuffer[page * WIDTH + col + 5] = 0x00     // spacing column
```

**Arbitrary $y$.** A glyph column that does not start on a page boundary straddles two pages. With $s = y \bmod 8$ and $p = \lfloor y/8 \rfloor$:

$$
\text{upper byte (page } p\text{)} \mathrel{|}= \text{col} \ll s, \qquad
\text{lower byte (page } p+1\text{)} \mathrel{|}= \text{col} \gg (8 - s)
$$

(for $s > 0$, truncating each result to 8 bits). The same principle generalises to taller fonts (16-pixel glyphs are two bytes per column) and to arbitrary bitmaps.

**Font formats.** Fonts from other ecosystems are often stored row-major (one byte per row, MSB on the left). They must be transposed, either offline when generating the table or with a per-pixel drawing routine. A per-pixel routine (loop over glyph pixels, call `set_pixel`) works with any format and any $y$, at the cost of speed. It is the clearest starting point when learning.

### 12.4 Bitmaps and images

A full-screen image is simply a 1024-byte array in GDDRAM format that is copied into the framebuffer (or sent directly). Converting an image requires thresholding or dithering it to 1 bit per pixel and packing it into vertical bytes as in Section 7.1. Image conversion tools commonly offer this as a "vertical byte" or "SSD1306" output mode.

---

## 13. Transferring the framebuffer efficiently

### 13.1 Full flush

The simplest correct approach, in horizontal addressing mode:

```
flush_all():
    command_stream([0x21, 0, WIDTH - 1, 0x22, 0, PAGES - 1])
    data_stream(framebuffer, length = WIDTH * PAGES)
```

Setting the window before every flush is cheap and protects against the pointers having drifted after an earlier partial write.

On I²C the data stream is split into several transactions if the library's transmit buffer is small. Each transaction begins with its own `0x40` control byte, and the controller's pointers continue where the previous transaction left off. See [`i2c-and-bit-banging.md` §13.5](i2c-and-bit-banging.md#135-writing-a-full-frame) for the chunked loop.

### 13.2 Cost of a flush over I²C

Each I²C byte costs 9 clocks (8 data bits plus ACK). For one data transaction carrying $n$ data bytes, the overhead is the address byte, the control byte, and START/STOP (roughly one more clock each, plus bus-free time). Ignoring software delay:

$$
t_{\text{txn}} \approx \frac{9\,(n + 2) + 2}{f_{SCL}}
$$

For a full frame split into $k$ chunks of $n = 1024 / k$ bytes, plus the 7-byte window command transaction:

$$
t_{\text{frame}} \approx \frac{9\,(1024 + 2k) + 2k + 9 \cdot 8 + 2}{f_{SCL}}
$$

At $f_{SCL} = 400\ \text{kHz}$:

- One transaction ($k = 1$): $t_{\text{frame}} \approx 9\,310 / 400\,000 \approx 23.3\ \text{ms}$.
- 32 chunks of 32 bytes ($k = 32$): $\approx 9\,930 / 400\,000 \approx 24.8\ \text{ms}$.

So chunking itself costs little; the practical limit is about 40 full frames per second at 400 kHz, and about 10 per second at 100 kHz. Software overhead between transactions in the `Wire` implementation adds to this and is best measured with a logic analyser.

### 13.3 Partial updates

When only part of the image changes (a counter, an icon), sending the whole frame is wasteful. Track which region changed and send only that:

```
// per page, record the smallest and largest column touched since the last flush
dirty_min[PAGES] = WIDTH, dirty_max[PAGES] = -1

on every framebuffer write at (x, page):
    dirty_min[page] = min(dirty_min[page], x)
    dirty_max[page] = max(dirty_max[page], x)

flush_dirty():
    for p from 0 to PAGES - 1:
        if dirty_max[p] < dirty_min[p]: continue
        command_stream([0x21, dirty_min[p], dirty_max[p], 0x22, p, p])
        data_stream(framebuffer[p*WIDTH + dirty_min[p] .. p*WIDTH + dirty_max[p]])
        reset dirty_min[p], dirty_max[p]
```

Each page update costs a window command (about 8 bytes on the wire) plus the changed columns, so it pays off once less than roughly 90 % of a page changes. A single updated 6×8 character costs about 16 bytes instead of 1024.

### 13.4 Tearing

The controller scans GDDRAM continuously while you write it, and I²C/SPI modules do not expose a frame-sync signal. A large update can therefore be displayed half-old and half-new for one frame. At 40 fps transfer and about 100 Hz refresh (Section 15) this is rarely visible for text, but can be noticed in animation. There is no general fix on these modules other than updating fast (SPI) or in small regions.

---

## 14. Hardware scrolling

The SSD1306 can scroll regions of the display by itself, without further host traffic. It shifts the **displayed** image continuously in a loop; once stopped, the RAM content may be shifted relative to where it was written.

### 14.1 Horizontal scroll (`26h` right, `27h` left)

| Byte | Meaning |
|---|---|
| A | Dummy, `00h` |
| B | Start page, 0 to 7 |
| C | Time interval between steps (frames), encoded |
| D | End page, 0 to 7 ($\ge$ B) |
| E | Dummy, `00h` |
| F | Dummy, `FFh` |

The interval code C[2:0] maps to a number of frames per one-column step:

| C | `000` | `001` | `010` | `011` | `100` | `101` | `110` | `111` |
|---|---|---|---|---|---|---|---|---|
| Frames | 5 | 64 | 128 | 256 | 3 | 4 | 25 | 2 |

### 14.2 Diagonal scroll (`29h`, `2Ah`) and scroll area (`A3h`)

`29h`/`2Ah` take A (dummy `00h`), B (start page), C (interval), D (end page) and E (vertical offset per step, 0 to 63 rows). Vertical movement applies within the area set by `A3h`, whose arguments are the number of fixed rows at the top and the number of rows in the scrolling area.

### 14.3 Rules

```
start_scroll():
    command_stream([0x2E])                       // stop any scroll first
    command_stream([0x26, 0x00, start, interval, end, 0x00, 0xFF])
    command_stream([0x2F])                       // activate

stop_scroll():
    command_stream([0x2E])
    // RAM may now be shifted: rewrite it before further partial updates
    flush_all()
```

- Deactivate (`2Eh`) **before** changing scroll parameters. The datasheet says changing them while scrolling is active may corrupt RAM.
- Do not write GDDRAM while scrolling. The scrolled content is moving under your writes, so partial updates land in the wrong place.
- After stopping, rewrite the displayed area from the framebuffer, because the framebuffer and GDDRAM are no longer aligned.

Hardware scrolling is useful for marquee text with zero CPU load. For anything more flexible, scrolling in the framebuffer and flushing is simpler to reason about.

---

## 15. Frame rate and timing

The panel's refresh rate (distinct from how fast the host can transfer data) is set by the oscillator and the `D5h`, `D9h` and `A8h` settings (datasheet §8.3):

$$
F_{\text{FRM}} = \frac{F_{\text{OSC}}}{D \times K \times \text{MUX}}
$$

where:

- $F_{\text{OSC}}$ is the internal oscillator frequency, selected by `D5h` A[7:4];
- $D$ is the divide ratio, A[3:0] $+ 1$;
- $K$ is the number of display clocks per row: phase 1 $+$ phase 2 $+$ a fixed 50 DCLK, so $K = 2 + 2 + 50 = 54$ at reset;
- MUX is the multiplex ratio, `A8h` argument $+ 1$.

The datasheet gives $F_{\text{OSC}}$ against its setting as a characteristic graph rather than a single number. Taking roughly $F_{\text{OSC}} \approx 370\ \text{kHz}$ at the reset setting **[approximate; read your revision's graph]**, the reset configuration gives

$$
F_{\text{FRM}} \approx \frac{370\,000}{1 \times 54 \times 64} \approx 107\ \text{Hz}
$$

With the common pre-charge `D9h, F1h`, $K = 1 + 15 + 50 = 66$ and $F_{\text{FRM}} \approx 88\ \text{Hz}$ under the same assumption. A 32-row panel refreshes about twice as fast for the same settings.

In practice the refresh rate matters in two situations: visible flicker in camera footage (raise $F_{\text{OSC}}$ via `D5h`, for example `F0h`), and interaction with tearing (Section 13.4).

---

## 16. Platform notes: Arduino Giga R1

### 16.1 I²C

- Use the hardware `Wire` buses; the primary bus is `Wire` on D20 (SDA) and D21 (SCL). See [`i2c-and-bit-banging.md` §12](i2c-and-bit-banging.md#12-platform-notes-arduino-giga-r1) for voltage levels, pull-ups, buffer sizes, and bit-banging.
- Set the clock to 400 kHz (`Wire.setClock(400000)`) after `Wire.begin()`. The default is 100 kHz, which makes full-frame updates four times slower.
- Power the module from **3.3 V** unless you have confirmed where its pull-ups connect.
- Run an I²C scanner first. An SSD1306 module should appear at `0x3C` or `0x3D`.

### 16.2 SPI

- The Giga's hardware SPI is on the 6-pin SPI header and on D11 to D13 **[check the official pinout for which pins map to which SPI peripheral on your core version]**. DC, CS and RES can be any GPIO.
- Use mode 0, MSB first, and up to 10 MHz. Start at 1 MHz to establish a working baseline, then raise it.
- Wrap each command or data burst in a transaction with explicit settings, so that another SPI device on the same bus cannot leave the bus in an incompatible mode.

### 16.3 Memory and performance

The Giga's SRAM makes framebuffer size irrelevant; even double-buffering (draw into one framebuffer while sending the other) is affordable. The bottleneck is the bus. At 400 kHz I²C, rendering time is negligible compared with the roughly 23 ms transfer time, so partial updates (Section 13.3) or SPI are the effective ways to increase update rate.

### 16.4 Using existing libraries

Libraries such as Adafruit_SSD1306 and U8g2 implement everything in this document. Reading their initialisation tables alongside Section 11 is a good exercise: you should be able to account for every byte they send. Their compatibility with the Giga's mbed core varies by version **[check each library's release notes]**.

---

## 17. Common pitfalls and diagnosis

### 17.1 Nothing on the screen

Work through these in order:

1. **Does the address ACK?** Run a scanner. If nothing answers at `0x3C` or `0x3D`, the problem is electrical or wiring: power, ground, SDA/SCL swapped, missing pull-ups, or a module strapped for SPI. See [`i2c-and-bit-banging.md` §14](i2c-and-bit-banging.md#14-common-pitfalls-and-debugging).
2. **Wrong address in code.** `0x78` is the 8-bit form of `0x3C`; `Wire` needs `0x3C`. Some modules ship strapped to `0x3D`.
3. **Charge pump not enabled.** ACKs are fine but the panel is dark: `8D 14` was not sent, or was sent after `AF`.
4. **Display never turned on.** `AF` missing.
5. **Reset pin floating** on a module that exposes `RST`.
6. **Sending arguments as data.** For example `0x40` followed by `0x81, 0xCF`: the contrast command was written into GDDRAM instead of executed. Check every multi-byte command is inside a `0x00` stream.
7. **Diagnose with `A5`.** Sending `A5` (all pixels on) after initialisation separates panel and power problems from data-path problems. If `A5` lights the panel, the controller is configured correctly and the fault is in how GDDRAM is written.

### 17.2 Image present but wrong

| Symptom | Likely cause | Fix |
|---|---|---|
| Every other row blank, or image vertically stretched and doubled | Wrong COM pin configuration | Toggle `DAh` between `12h` and `02h` |
| Only top half (or quarter) shows, or image squashed | Wrong multiplex ratio | `A8h` = rows − 1 |
| Mirrored left/right | Segment remap | Swap `A0`/`A1`, then rewrite the image |
| Upside down | COM scan direction | Swap `C0`/`C8` |
| Rotated 180° | Both of the above | Swap both |
| Image wraps or shifts vertically | Start line or offset not 0 | `40h`, `D3h 00h` |
| Random pixels at start-up | GDDRAM not cleared | Clear before `AF` |
| Image shifted right by 2 columns, noise in last columns | Controller is SH1106 | Section 17.3 |
| Bands of image move after a scroll | RAM shifted by hardware scroll | Rewrite after `2Eh` |
| Characters cut through the middle | Glyph drawn at non-page-aligned $y$ without splitting across pages | Section 12.3 |

### 17.3 SH1106 confusion

The Sino Wealth SH1106 is used on many modules that look identical to SSD1306 modules, particularly 1.3-inch ones (0.96-inch modules are more often SSD1306) **[a heuristic, not a rule; sellers frequently mislabel]**. It shares the I²C addresses, the control-byte scheme, and most single-byte commands, so SSD1306 code partially works on it, which makes the fault confusing. The key differences, from the [SH1106 datasheet](https://shop-archive.boxtec.ch/pub/diverse/SH1106.pdf):

| Aspect | SSD1306 | SH1106 |
|---|---|---|
| GDDRAM | 128 × 64 | 132 × 64; a 128-pixel panel is usually centred on columns 2 to 129 |
| Addressing modes | Horizontal, vertical, page | Page only; `20h`, `21h`, `22h` are not supported |
| Panel supply | Charge pump, `8Dh` | DC-DC converter control `ADh`, then `8Bh` on / `8Ah` off |
| Read over I²C | Not available | Supported **[per SH1106 datasheet; I have not verified on hardware]** |

Symptoms when SSD1306 code drives an SH1106: the image is shifted 2 columns to the right with a strip of noise at the right edge (the 4 extra RAM columns were never written), and full-frame flushes that rely on horizontal mode fill only the first page, or repeat, because the window and mode commands are ignored.

The robust approach is to write the driver against **page addressing mode** (Section 8.1), with a configurable column offset (0 for SSD1306, 2 for SH1106). Such a driver works on both.

### 17.4 Related controllers

- **SSD1309:** larger panels (often 2.4-inch 128×64). Command-compatible for most purposes, but has no internal charge pump; modules include a boost converter for $V_{CC}$ **[check the SSD1309 datasheet before reusing an SSD1306 init sequence]**.
- **SSD1315:** marketed as a drop-in SSD1306 replacement on some modules **[unverified]**.
- **SH1107:** 128×128, different memory orientation; not a drop-in replacement.

### 17.5 Longevity

OLED pixels age with on-time and brightness, so a static image burns in over months of continuous use. For permanently powered projects, reduce contrast, turn the display off (`AE`) when not needed, or periodically shift or invert the content.

---

## 18. Summary checklist

**Hardware**
- [ ] Module's interface (I²C or SPI) and controller (SSD1306 or SH1106) identified.
- [ ] Module powered from 3.3 V, or its pull-ups confirmed not to reach the Giga's pins at 5 V.
- [ ] Reset pin driven or pulled up, if exposed.
- [ ] I²C: scanner finds `0x3C` or `0x3D`. SPI: mode 0, MSB first, at most 10 MHz.

**Protocol**
- [ ] Every I²C transaction starts with a control byte: `0x00` for commands and their arguments, `0x40` for GDDRAM data.
- [ ] Multi-byte commands never split across transactions or sent as data.
- [ ] I²C clock at 400 kHz.

**Initialisation**
- [ ] Display off first; `8D 14` before `AF`.
- [ ] `A8h` and `DAh` match the panel size and glass routing.
- [ ] Orientation (`A0`/`A1`, `C0`/`C8`) set before writing image data.
- [ ] Scroll deactivated, GDDRAM cleared, then display on.

**Drawing and transfer**
- [ ] Framebuffer in GDDRAM layout: page-major, vertical bytes, LSB at top.
- [ ] Addressing mode and position commands consistent (window commands with horizontal mode, `B0h`/`00h`/`10h` with page mode).
- [ ] Partial updates used where bus time matters.
- [ ] No GDDRAM writes while hardware scrolling is active.
