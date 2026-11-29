# ANCHOR

ANCHOR receives Bluetooth LE trainer frames from YACHT and forwards them over
UART to EdgeTX. Supported firmware uses Nordic's Shorter Connection Intervals
(SCI). The TX15 reference build negotiated 875 µs with LE 2M.

- [Bill of materials and TX15 wiring](BOM.md)
- [Firmware and build options](platforms/nordic-nrf52840/README.md)
- [USB UF2 recovery and TX15 USB and Bluetooth DFU](platforms/nordic-nrf52840/docs/XIAO-VALIDATION.md)
- [EdgeTX and YACHT integration guide](https://github.com/Doncuppjr/edgetx/blob/main/docs/demos/TX15-ANCHOR-YACHT-PIPELINE.md)

## Build

Use an initialized nRF Connect SDK 3.3.0 workspace with its toolchain active.
Run the commands from the ANCHOR repository.

```sh
make build BOARD=xiao_ble/nrf52840
make build BOARD=xiao_ble/nrf52840/sense
make test
```

Both builds enable SCI. The Sense is the hardware-validated TX15 reference.
Copy the application UF2 from
`build/<board-with-dashes>/nordic-nrf52840/zephyr/zephyr.uf2` to the XIAO
bootloader drive for direct USB installation. For TX15 Bluetooth DFU, use
the opt-in build and bootloader procedure in the validation guide.

The nRF54L15 and nRF54LM20A are planned targets.

The FrSky-compatible trainer protocol and GATT identifiers were documented
with reference to [Cliff’s BTWifiModule](https://github.com/dlktdr/BTWifiModule).
