# ANCHOR repository guide

ANCHOR is the Bluetooth LE central and UART trainer bridge for EdgeTX.
YACHT is the separate head tracker. Supported firmware targets Nordic
hardware with Shorter Connection Intervals (SCI). The current targets are
XIAO nRF52840, XIAO nRF52840 Sense, XIAO nRF54L15, and XIAO nRF54LM20A V1.0. The Sense is
the TX15 bench reference. The LM20A is also bench-tested with the TX16S Mk3.

## Build and check

Use nRF Connect SDK 3.4.3 for the XIAO nRF54L15 and SDK 3.3.0 for the other existing targets.
Run these commands from the repository root.

```sh
make build BOARD=xiao_ble/nrf52840
make build BOARD=xiao_ble/nrf52840/sense
make build BOARD=xiao_nrf54l15/nrf54l15/cpuapp
make build BOARD=xiao_nrf54lm20a/nrf54lm20a/cpuapp \
  SEEED_BOARD_ROOT=/path/to/platform-seeedboards/zephyr/nrf
make test
python3 -m unittest discover -s platforms/nordic-nrf52840/tests -p 'test_*.py'
```

The uploader tests use `bleak` and `adafruit-nrfutil`. The nRF52840 builds
include `conf/control.conf` and `conf/sci-bench.conf` by default. Include both
if overriding `EXTRA_CONF_FILE`. Reserve `conf/ble-dfu-bench.conf` for the
controlled Legacy BLE DFU bench configuration.

[GitHub Actions](.github/workflows/firmware.yml) builds all four targets and checks
`CONFIG_BT_SHORTER_CONNECTION_INTERVALS=y` in the generated configuration.
The Nordic CI container needs GNU Make. Use
`west update --narrow -o=--depth=1` for a shallow SDK checkout so west fetches
the manifest's pinned revisions directly. Keep the GitHub and GitLab build
commands aligned. Publish nRF52840 UF2 and HEX and the nRF54L15 and LM20A CMSIS-DAP HEX through CI artifacts or release assets.

## Hardware and updates

- Use 3.3 V UART logic and a common ground. TX15 PB9 (TX) goes to XIAO D7
  (RX), PB8 (RX) goes to D6 (TX), and PH11 is active-low module enable on D0.
  Verify the connector and supply on the actual radio revision. [BOM and wiring](BOM.md)
- Preserve direct USB UF2 recovery, TX15 USB UART DFU and the opt-in Nordic
  Legacy BLE DFU path. Use the application HEX to generate a DFU ZIP with
  `make dfu-package`. Match the bootloader before testing a module update.
  [Bootloader patches](platforms/nordic-nrf52840/bootloader/README.md) ·
  [Flashing and recovery](platforms/nordic-nrf52840/docs/XIAO-VALIDATION.md)
- Check the negotiated interval and LE PHY on hardware. The reference pair
  negotiated 875 µs at LE 2M. For trainer or update changes, bench-check
  channel flow, update completion, and reconnection with the matching TX15
  build. [EdgeTX integration guide](https://github.com/Doncuppjr/edgetx/blob/main/docs/demos/TX15-ANCHOR-YACHT-PIPELINE.md)

## Docs and publishing

[GitHub Pages](https://doncuppjr.github.io/anchor/) serves the Nordic
installation guide from [`docs/pages/`](docs/pages/). The
[Pages workflow](.github/workflows/pages.yml) publishes that directory.
Use focused branches and review builds before merging into `main`.
Keep generated binaries out of Git history. Preserve attribution and
license notices. BTWifiModule is a protocol reference.
