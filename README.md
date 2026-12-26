# tester7b0
Custom industrial interface tester board.

* stm32h7b0vb: 280 MHz, 128 KB ROM, 1.4 MB RAM
* 2 x 8 MB PSRAM on octo-SPI (optional)
* TFT 5.0" 800x480 with Goodix GT911 touchscreen
* 1 x USB host (full-speed)
* 1 x SD card
* 1 x UART with USB-to-serial converter CH340 (isolated)
* 1 x UART 1.8 V standard
* 1 x UART 3.3 V standard
* 2 x RS232
* 4 x RS485
* 2 x CAN
* 1 x I2C 3.3 V
* 1 x SPI 3.3 V
* 9 x GPIO 3.3 V
* 2 x DAC
* 2 x ADC
* 1 x PWM Buzzer
* Power: 5.0 V >1.0 A via DC005 jack

## Building

```
git clone --recurse-submodules https://github.com/b-dmitry1/tester7b0.git
```

`stm32/` is used as a read-only HAL library (git submodule). The loader and
loaded test applications are built inside the `libstm32-builder` Docker image:

```sh
./build.sh loader       # loader/bin/firmware.elf, .bin, .hex
./build.sh apps/ls      # apps/ls/bin/ls.7b0
```

See `apps/README.md` for the `.7b0` application format and loader API contract.
