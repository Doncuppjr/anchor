# Hardware notes

Current reference: Seeed XIAO nRF52840 Sense, Zephyr xiao_ble/nrf52840/sense.

| Function | XIAO pin | MCU GPIO |
| --- | --- | --- |
| UART TX (application and DFU) | D6 | P1.11 |
| UART RX (application and DFU) | D7 | P1.12 |
| Active-low enable sense | D0 | P0.02 |
| Green application heartbeat | onboard | P0.30 |
| Red / blue bootloader LEDs | onboard | P0.26 / P0.06 |

All three LEDs are active low. UART starts at 57600, switches to 115200; DFU is 115200 8N1, no flow control. No switched VCC control on XIAO. See [bench validation](docs/XIAO-VALIDATION.md).

## Historical Pro Micro target (retired)

Reference target: Pro Micro nRF52840 using Zephyr board target
`promicro_nrf52840/nrf52840/uf2`.

| Interface | Signal | MCU pin | Notes |
| --- | --- | --- | --- |
| Application UART | TX | P0.09 | UARTE0, 115200 8N1 |
| Application UART | RX | P0.10 | UARTE0, 115200 8N1 |
| USB diagnostics | CDC ACM | USB | Separate from UARTE0 |
| Bootloader UART DFU | TX | P0.09 | Custom Adafruit bootloader config |
| Bootloader UART DFU | RX | P0.10 | Custom Adafruit bootloader config |

The generated devicetree maps UARTE0 TX to P0.09 and RX to P0.10. Use 3.3 V
TTL, common ground, crossed TX/RX, and no CTS/RTS for the current configuration.
Do not connect 5 V UART logic. Verify the actual board revision and pin labels
before attaching the TX15 harness.

The USB CDC console is selected as Zephyr's `zephyr,console`; it is not the
application UART. Use it for diagnostics and the current `UART_START` / `BT_START`
commands. The application data and AT channel is UARTE0.

## XIAO nRF54LM20A V1.0 bench target

The non-Sense board uses the onboard CMSIS-DAP debugger and its UART20 USB
serial bridge. Build with nRF Connect SDK 3.3.0 and Seeed's
[board definitions](https://github.com/Seeed-Studio/platform-seeedboards)
(tested revision `b791542c0c85ba67ba434df11d0612fe92fe0a2d`):

```sh
make build BOARD=xiao_nrf54lm20a/nrf54lm20a/cpuapp \
  SEEED_BOARD_ROOT=/path/to/platform-seeedboards/zephyr/nrf
west flash -d build/xiao_nrf54lm20a-nrf54lm20a-cpuapp --runner openocd
```

The board is flashed directly at address zero. Seeed's OpenOCD board
configuration can erase and unlock the factory-protected application on
first programming. The nRF52840 UF2 and UART update paths are unavailable
on this target. The board stays awake for USB-only diagnostics until it
sees active-low host enable. After the radio releases enable, the firmware
can enter System OFF and reports a low-power wake on the next boot.

Attach the external antenna before the radio test. Open the CMSIS-DAP
serial port at 115200 and send `PING` to check the build. With Yacht
advertising, send `BT_START <YACHT-MAC>` using 12 uppercase hexadecimal
digits without separators. Confirm a successful subscribe, `PHY tx=2
rx=2`, and a successful `SCI interval_us=...` event below 7500 µs.
Check that valid trainer frames keep increasing. `BT_STOP` disconnects.

For the TX15 hookup, use 3.3 V signals and a shared ground.

| Radio AUX-UART4 signal | XIAO nRF54LM20A signal |
| --- | --- |
| TX (PB9) | D7 (P1.09, UART21 RX) |
| RX (PB8) | D6 (P1.08, UART21 TX) |
| SYNC/module enable (PH11, active-low) | D0 (P1.00) |
| GND | GND |

For a USB-powered bench test, isolate the radio's 5 V lead. The UART starts
at 57600 and accepts the EdgeTX `AT+BAUD1M` handshake. `AT+BAUD4` retains
its legacy meaning of 115200 baud. The header's UART21 supports up to
1 Mbaud. Nordic's 4 Mbaud interface is UARTE00 on P2 and requires a
different board connection.

For the TX16S Mk3, configure AUX2 as Bluetooth module. USART3 PB10 (TX)
connects to D7, PB11 (RX) connects to D6, and the active-low enable on PE6
connects to D0. Use a common ground and the appropriate board power supply.

In EdgeTX Bluetooth, use a bench model set to Master/Bluetooth, connect Yacht,
then select Headphones to scan for the nice!nano and play a test cue. The
speaker uses a separate LE 2M link at 7.5 ms. On the Mk3 bench, all 22 ADPCM
blocks in one test cue reached the nice!nano while Yacht stayed at 875 µs SCI.
