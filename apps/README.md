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

## Build

The `stm32` directory is used only as a read-only HAL library (submodule).
All loader/application SDK files live in this repository.

```sh
./build.sh loader                # loader/bin/firmware.elf, .bin, .hex
./build.sh apps/ls               # apps/ls/bin/ls.7b0
./build.sh apps/cat              # apps/cat/bin/cat.7b0
./build.sh apps/gfxtest          # apps/gfxtest/bin/gfxtest.7b0
```

Or from a project directory:

```sh
cd loader && ./_compile.sh
cd apps/ls && ./_compile.sh
```

`build.sh` mounts `stm32` as `/libstm32` (read-only) and the repository root as
`/project` inside the `libstm32-builder` Docker image.

Copy `apps/ls/bin/ls.7b0` and/or `apps/cat/bin/cat.7b0` to the SD card root,
connect UART1 at 115200 and type in the loader prompt:

```text
> ls
> cat TEST.TXT
```

File names are 8.3 short names for now.

## SDK files

* `loader/loader_api.h` — loader API table, app header and constants.
* `apps/common/app_start.c` — application startup and image header.
* `apps/common/config.h` — default config for applications.
* `apps/common/stm32h7b0_app.ld` — application linker script (ITCM/DTCM/AXI).
* `apps/common/app.mk` — application build rules.
