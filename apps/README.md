# Loaded applications for tester7b0

Applications are built as `.7b0` images and loaded by `loader` from the SD card
into ITCM.

## Memory layout

* Loader: DTCM `0x20000000..0x20007fff` (32 KB), flash `0x08000000`.
* Application code/rodata: ITCM `0x00000000..0x0000ffff` (64 KB).
* Application data/bss: DTCM `0x20008000..0x2001efff` (92 KB);
  main task stack: top 4 KB `0x2001f000..0x2001ffff`.
* Application AXI RAM: `0x24000000..0x2409ffff` (640 KB, cacheable) —
  fonts, images, large buffers (`.axi_ram` section, NOLOAD).
* Framebuffer: `0x240a0000..0x240fdbff` (800×480×8bpp, non-cacheable).
* Loader `.axi_ram`: `0x240fdc00..0x240fe3ff` (2 KB).
* Application AXI DMA: `0x240fe400..0x240fffff` (7 KB, non-cacheable,
  `.axi_dma` section, NOLOAD).
* Loader API table: fixed flash address `0x08000400`.

The `.7b0` file is a flat binary produced by `objcopy -O binary`. Its first
32 bytes are `app_header_t` (see `loader/loader_api.h`).

## Application contract

* Application defines `int main(int argc, char **argv)` and returns to the loader.
  `argv[0]` is the program name as entered, `argv[argc] == NULL`.
* The loader keeps its own vector table and handles all interrupts. Callbacks/IRQ
  handlers are not forwarded into loaded programs; use polling APIs such as
  `can_recv`, `adc_poll`, `uart_recv_byte`, etc.
* Application accesses HAL/FatFs through `LOADER->...` (a pointer to the loader
  API table).
* The loader owns pin configuration for UART, I2C, SPI, CAN, ADC, DAC and TFT.
  Applications must not reconfigure those pins; use the HAL open/transfer
  functions through `LOADER->...`.
* The loader does not print or use FatFs while an application is running.
  Within the application, `printf` and FatFs must be used from only one task.
* Do not change VTOR, system clock or TIM4 configuration.
* The API table is append-only: existing fields keep their positions, new fields
  are added at the end with a version bump. `app_header_t.api_version` is the
  minimum API version required by the application; override `APP_API_VERSION`
  at build time if the application does not need the latest version.
* API version 2 passes `argc/argv` to `app_start(argc, argv)`.
* API version 3 adds console, display/drawing, PWM, task and return-command APIs.
* API version 7 adds the USB keyboard event queue (`kbd_read_events`).
* API version 8 adds USB joystick events to the same queue (marked by bit 21).

## FreeRTOS tasks

The application runs as a FreeRTOS task with a fixed 4096-byte stack at the top
of application DTCM. It may create up to 3 additional tasks:

```c
int  LOADER->task_create(name, entry, arg, stack_buffer, stack_size_bytes,
                         priority, &handle);
void LOADER->task_delete(handle);   /* NULL = delete current task */
void LOADER->task_yield(void);
void LOADER->task_delay_ms(uint32_t ms);
```

The application allocates stack buffers itself (8-byte aligned, inside its own
DTCM or AXI RAM). Before returning from `main`, the application must stop all
tasks it created.

## Console

```c
void LOADER->console_putc(int ch);
int  LOADER->console_getc(void);   /* -1 if no data */
```

`console_getc` is non-blocking. Input `\r`, `\n` and `\r\n` are normalized to a
single `\n`; `console_putc('\n')` outputs `\r\n` without duplicating `\r` when
the previous character was already `\r`.

## Display and PWM

The loader initializes LTDC for `vga800x480x8` with framebuffer at
`0x240a0000` and a default 64-color palette (2 bits per channel, repeated to
256 entries). Drawing helpers run from loader flash:

```c
LOADER->screen_clear(color);
LOADER->screen_pixel(x, y, color);
LOADER->screen_line(x0, y0, x1, y1, color);
LOADER->screen_fill_rect(x, y, width, height, color);
LOADER->screen_text(x, y, text, color);
LOADER->screen_set_color(index, r, g, b);
LOADER->screen_set_default_palette();
LOADER->font8x8;   /* 224 * 8 bytes, chars 32..255, MSB = left pixel */
```

PWM helpers wrap the timer PWM functions:

```c
LOADER->pwm_init(timer, freq_hz);
LOADER->pwm_set(timer, channel, value);
LOADER->pwm_set_u16(timer, channel, duty);
LOADER->pwm_disable(timer);
```

The board provides `PA0` (TIM5_CH1) for analog output via RC filter and `PE13`
(TIM1_CH3) for the buzzer.

## Return command

An application may request the next program to run before returning:

```c
LOADER->set_return_command("CAN1 arg"); /* run CAN1.7B0 with argument */
LOADER->set_return_command("");         /* run default application (GUI) */
```

If the function is not called, the loader shows its normal prompt.

## Touch (GT911)

```c
LOADER->gt911_reset();
int ok = LOADER->gt911_probe();  /* reads 7 bytes from register 0x8047 */
uint8_t buf[8];
LOADER->gt911_read_regs(0x8140, buf, 4); /* raw register read */
multitouch_t mt;
LOADER->gt911_get_multitouch(&mt);
/* mt.count = 0..2; mt.points[i].x / .y / .id */
```

GT911 is connected to I2C2 (`PB10` SCL, `PB11` SDA, `PC0` INT, `PC1` RST).
The loader owns those pins and provides the driver from flash.

## Command line

The loader accepts a command line up to 256 characters. The first token is the
program name (8.3 short name, `.7B0` extension is added automatically); the rest
are passed to the program as `argv[1..]`.

* Spaces and tabs separate arguments; extra spaces are ignored.
* Single and double quotes group text with spaces: `prog "a b" 'c d'`.
* Backslash escapes the next character: `prog a\ b` passes one argument `a b`.
* Empty quotes `""` produce an empty argument.
* Up to 32 arguments are supported.

Examples:

```text
> ls
> ls SUBDIR
> ls "my dir"
> ls my\ dir
```

## I2C scanner

`apps/i2cdetect` probes an I2C bus and prints a Linux `i2cdetect`-style
address map. Loader and FatFs support 8.3 short names only, so the image is
`i2cdet.7b0` (the `i2cdetect` name is 9 characters and would be rejected by
the loader).

```text
> i2cdet 1
     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f
00:                         -- -- -- -- -- -- -- -- 
10: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
20: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
30: -- -- -- -- -- -- -- -- -- -- -- -- 3c -- -- -- 
40: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
50: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
60: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
70: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- 
```

* `BUS` is the HAL I2C port number, `1..4`: `I2C1` is the external 3.3 V
  connector (`PB8` SCL, `PB9` SDA), `I2C2` is the GT911 touch controller
  (`PB10` SCL, `PB11` SDA).
* Addresses `0x08..0x7f` are probed at 100 kHz with a one-byte read (the HAL
  does not put zero-length transfers on the bus). Addresses `0x00..0x07` are
  reserved and are shown as blank cells, like Linux `i2cdetect` does.
* `--` — no answer (NACK), `XX` — probe error (bus busy/timeout),
  `nn` — device answered with ACK at address `nn`.

## UART bridge

`apps/uartbridge` turns the board into a UART interface converter: it switches
the console UART1 and the selected board UART to the same baud rate and
forwards every byte in both directions. Loader and FatFs support 8.3 short
names only, so the image is `uartbr.7b0`. Both ports are opened as 8N1.

```text
> uartbr 4 9600
UART1 <-> UART4 (RS485) bridge, 9600 baud, 8N1
Switch terminal to 9600 baud. Press Reset to exit.
```

* `UART` is the HAL port number of the second UART: `2` and `10` — RS232,
  `3` — 1.8 V, `9` — 3.3 V, `4`, `5`, `7`, `8` — RS485. UART1 is the console,
  UART6 is not wired on this board.
* For the RS485 ports the transceiver direction pin is passed to
  `uart_open` (`PD5` for UART4, `PD4` for UART5, `PC9` for UART7, `PB7` for
  UART8), so the HAL switches the line direction automatically.
* The program never returns: switch the terminal to the new baud rate after
  starting it, and press Reset to exit.
* Baud rate limits: the HAL programs the 16-bit USART BRR register as
  `APB / baud`, so with the 140 MHz APB clock the valid range is
  `2137..9032258` baud (2400 and above work, 1200 does not). An unsupported
  rate is rejected with the valid range printed.
* Note: the loader is built from the HAL without `NO_GOBOOT`, so the byte
  sequence `GoBoot` received on any UART resets the MCU.

## USB keyboard and joystick

The loader polls a USB boot-protocol keyboard and an 8-byte USB joystick on the
OTG_HS port (`PA11`/`PA12`, `OTG_HS_IRQn`) and exposes decoded events through a
single 32-entry queue. The loader owns the USB pins and the OTG_HS interrupt;
applications must not reconfigure them. USB host support is enabled by default
in the loader (`USE_USB_HOST=1`).

```c
uint32_t events[LOADER_INPUT_QUEUE_SIZE]; /* same as LOADER_KBD_QUEUE_SIZE */
int n = LOADER->kbd_read_events(events, LOADER_INPUT_QUEUE_SIZE);
```

`kbd_read_events` returns the number of events read (`0..max_events`). The
queue is cleared before each application starts. Passing `NULL` as the buffer
clears the queue and returns `0`; a non-positive `max_events` reads nothing.

Each event is a 32-bit word:

| Bits | Meaning |
|------|---------|
| `0..7` | ASCII character on press (US layout, Shift applied; for joystick letters), `0` on release or when there is no ASCII |
| `8..14` | XT set 1 scancode without the `E0` prefix (for joystick — virtual key scancode) |
| `15` | `1` = key release |
| `16` | `1` = extended scancode (`E0`): arrows, Ins/Del/Home/End/PgUp/PgDn, keypad `/` and Enter, GUI, Menu |
| `17..20` | Modifier snapshot: Ctrl, Shift, Alt, GUI (left and right merged) |
| `21` | `1` = joystick event, `0` = keyboard event (API version 8) |
| `22..31` | Reserved, `0` |

Helpers in `loader_api.h`: `LOADER_KBD_EVENT_ASCII(ev)`,
`LOADER_KBD_EVENT_SCANCODE(ev)`, `LOADER_KBD_EVENT_IS_RELEASE(ev)`,
`LOADER_KBD_EVENT_IS_EXTENDED(ev)`, `LOADER_KBD_EVENT_MODIFIERS(ev)`,
`LOADER_KBD_EVENT_IS_JOYSTICK(ev)` and `LOADER_KBD_MOD_CTRL/SHIFT/ALT/GUI`.

Modifiers also generate their own events (`0x1D` Ctrl, `0x2A` Shift, `0x38` Alt,
`E0 5B` GUI). Within one USB report releases are queued before presses, and
modifier presses before ordinary key presses. When the queue is full the oldest
event is dropped. Print Screen and Pause are not supported (they use multi-byte
`E0`/`E1` sequences); Caps Lock, AltGr and key repeat are not implemented. Only
the US layout is supported.

### Joystick

Joystick events share the keyboard queue and are delivered only to applications
whose `.7b0` header requires loader API version 8 or newer; older applications
see keyboard events only. The joystick state is tracked continuously, and
events are queued only when a button changes state — idle 100 Hz reports produce
no events. Within one report releases are queued before presses. As with the
keyboard, the queue is cleared before an application starts while the previous
button state is kept, so a button held across the launch produces a release but
no synthetic press.

Supported profile: report ID `0x01`, 8-byte report. Other joystick formats are
ignored.

| Report byte | Meaning |
|-------------|---------|
| `0` | Report ID, must be `0x01` |
| `1..2` | Ignored (`0x80` in this device) |
| `3` | X axis, `0x7F` center; `<= 0x3F` = Left, `>= 0xC0` = Right |
| `4` | Y axis, `0x7F` center; `<= 0x3F` = Up, `>= 0xC0` = Down |
| `5` | Buttons: bit 4 `0x10` X, bit 5 `0x20` A, bit 6 `0x40` B, bit 7 `0x80` Y (low nibble `0x0F` ignored) |
| `6` | Buttons: bit 0 `0x01` D, bit 1 `0x02` E, bit 2 `0x04` F, bit 3 `0x08` G, bit 4 `0x10` Select, bit 5 `0x20` Start |
| `7` | Ignored |

Virtual key mapping:

| Joystick input | Event scancode | Event ASCII |
|---|---|---|
| Left / Right / Up / Down | `E0 4B` / `E0 4D` / `E0 48` / `E0 50` | `0` |
| A / B / X / Y | `0x1E` / `0x30` / `0x2D` / `0x15` | `'a'` / `'b'` / `'x'` / `'y'` |
| D / E / F / G | `0x20` / `0x12` / `0x21` / `0x22` | `'d'` / `'e'` / `'f'` / `'g'` |
| Select / Start | `0x1F` / `0x14` | `'s'` / `'t'` |

Axes are exposed only as digital directions (with a dead band around `0x7F`);
analog values are not reported. All joystick events have bit 21 set, modifier
bits `0`, and ASCII `0` on release.

## Build

The `stm32` directory is used only as a read-only HAL library (submodule).
All loader/application SDK files live in this repository.

```sh
./build.sh loader                # loader/bin/firmware.elf, .bin, .hex
./build.sh apps/ls               # apps/ls/bin/ls.7b0
./build.sh apps/cat              # apps/cat/bin/cat.7b0
./build.sh apps/gfxtest          # apps/gfxtest/bin/gfxtest.7b0
./build.sh apps/i2cdetect        # apps/i2cdetect/bin/i2cdet.7b0
./build.sh apps/uartbridge       # apps/uartbridge/bin/uartbr.7b0
./build.sh apps/kbdtest          # apps/kbdtest/bin/kbdtest.7b0
```

Or from a project directory:

```sh
cd loader && ./_compile.sh
cd apps/ls && ./_compile.sh
```

`build.sh` mounts `stm32` as `/libstm32` (read-only) and the repository root as
`/project` inside the `libstm32-builder` Docker image.

Copy `apps/ls/bin/ls.7b0`, `apps/cat/bin/cat.7b0`,
`apps/i2cdetect/bin/i2cdet.7b0`, `apps/uartbridge/bin/uartbr.7b0` and/or
`apps/kbdtest/bin/kbdtest.7b0` to the SD card root, connect UART1 at 115200 and
type in the loader prompt (`kbdtest` prints `KBD` and `JOY` event sources):

```text
> ls
> cat TEST.TXT
> i2cdet 1
> uartbr 4 9600
> kbdtest
```

File names are 8.3 short names for now.

## SDK files

* `loader/loader_api.h` — loader API table, app header and constants.
* `apps/common/app_start.c` — application startup and image header.
* `apps/common/config.h` — default config for applications.
* `apps/common/stm32h7b0_app.ld` — application linker script (ITCM/DTCM/AXI).
* `apps/common/app.mk` — application build rules.
