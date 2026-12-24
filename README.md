# ANCHOR

ANCHOR connects EdgeTX to [YACHT](https://github.com/Doncuppjr/yacht), [RIO](https://github.com/Doncuppjr/rio), and compatible Bluetooth audio receivers. It relays orientation or legacy trainer frames, provides the UART-to-BLE transport for RIO, and can relay radio audio. Each connection has its own lifecycle and timing.

| Hardware | Role |
| --- | --- |
| XIAO nRF54L15 | Current TX16S Mk3 reference on AUX2/USART3. Uses NCS 3.4.3 and negotiated UART up to 4 Mbaud. The Sense board was used on the bench. ANCHOR does not need its IMU. |
| XIAO nRF54LM20A V1.0 | Also tested on the Mk3, including the audio-relay path. The published build uses NCS 3.3.0 and Seeed's board definitions. |
| XIAO nRF52840 and Sense | Supported with NCS 3.3.0. The Sense is the original TX15 AUX3 hardware and UF2 recovery reference. |
| nRF52840 nice!nano / Pro Micro | Optional separate speaker receiver with an I²S amplifier. Uses matching Anchor firmware. |

The everyday tracking reference is **2.5 ms SCI on LE 2M**. The earlier TX15 pair demonstrated 875 µs under a different load. RIO Monitor uses the newest channel snapshot, a 200 Hz radio source on the Mk3, and the phone's actual negotiated BLE interval. The radio owns its model, mixer and RF timing.

- [Wiring and BOM](BOM.md)
- [A6 shared carrier for YACHT and ANCHOR](hardware/yacht/A6/README.md) - untested hardware review, charging disabled
- [YACHT A4 head tracker hardware](hardware/yacht/A4/README.md) · [Assembly BOM](hardware/yacht/A4/sourcing/A4-five-board-BOM.csv) · [Schematic](hardware/yacht/A4/Yacht.pdf) — untested prototype, charging disabled
- [Firmware options](platforms/nordic-nrf52840/README.md)
- [TX15 USB UF2 and module-update guide](platforms/nordic-nrf52840/docs/XIAO-VALIDATION.md)
- [Speaker receiver](platforms/nice-nano/README.md)
- [EdgeTX integration guide](https://github.com/Doncuppjr/edgetx/blob/main/docs/demos/TX15-ANCHOR-YACHT-PIPELINE.md)

## Build

Use the SDK toolchain from the matching row above in an initialized workspace. Run the commands from the ANCHOR repository.

```sh
make build BOARD=xiao_ble/nrf52840
make build BOARD=xiao_ble/nrf52840/sense
make build BOARD=xiao_nrf54l15/nrf54l15/cpuapp
make build BOARD=xiao_nrf54lm20a/nrf54lm20a/cpuapp SEEED_BOARD_ROOT=/path/to/platform-seeedboards/zephyr/nrf
make test
```

Use the nRF52840 application UF2 on the matching XIAO bootloader. For the nRF54 boards, use the matching CMSIS-DAP HEX and SWD path. [CI build matrix and artifacts](https://github.com/Doncuppjr/anchor/actions/workflows/firmware.yml)

The FrSky-compatible trainer protocol and GATT identifiers were documented with reference to [Cliff’s BTWifiModule](https://github.com/dlktdr/BTWifiModule).
