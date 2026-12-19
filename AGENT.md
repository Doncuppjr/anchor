# ANCHOR repository guide

ANCHOR is the Bluetooth LE central and UART trainer bridge for EdgeTX.
YACHT is the separate head tracker. Supported firmware targets Nordic
hardware with Shorter Connection Intervals (SCI). The current targets are
XIAO nRF52840, XIAO nRF52840 Sense, XIAO nRF54L15, and XIAO nRF54LM20A V1.0. The nRF52840 Sense is the original TX15 reference. The nRF54L15 is the current Mk3/RIO reference and the non-Sense LM20A was also tested there.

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
- Check the negotiated interval and LE PHY on hardware. The current Mk3 reference pair uses 2.5 ms SCI at LE 2M. The earlier TX15 benchmark negotiated 875 µs under a different load. For trainer or update changes, bench-check
  channel flow, update completion, and reconnection with the matching TX15
  build. [EdgeTX integration guide](https://github.com/Doncuppjr/edgetx/blob/main/docs/demos/TX15-ANCHOR-YACHT-PIPELINE.md)

## Docs and publishing

[GitHub Pages](https://doncuppjr.github.io/anchor/) serves the Nordic
installation guide from [`docs/pages/`](docs/pages/). The
[Pages workflow](.github/workflows/pages.yml) publishes that directory.
Use focused branches and review builds before merging into `main`.
Keep generated binaries out of Git history. Preserve attribution and
license notices. BTWifiModule is a protocol reference.

## RIO transport and bench decisions

- For Monitor channels and live telemetry, keep the newest complete sample per
  stream. Preserve the source timestamp. Build the notification near the next
  usable BLE event using the latest register, with one Monitor notification in
  flight. A repeated value retains its original timestamp. Resume after a
  missed event or reconnect with the newest sample. Keep settings, edits and
  their acknowledgments on the reliable request/reply path.
- Use the negotiated phone interval and controller event timing. The bench
  Fold3 went from 45 ms at connection to 15 ms after Monitor subscribed.
  Treat Android's connection priority as a preference. Leave independent
  timing for Yacht and radio UART traffic.
- Keep Yacht at 2.5 ms SCI on LE 2M and the Mk3 Monitor source at 200 Hz when
  reproducing comparisons. Capture generation timestamps, delivery gaps,
  p95 age, missed events, and reconnect recovery. Measure tracker latency
  separately. A faster interval can leave fewer usable slots.
- In a short paired test, the LE 2M spare missed about 76% of slots at 875 µs
  and 33% at 2.5 ms with the first send placed near the midpoint between Yacht
  slots. Both delivered about 214–219 Monitor notifications/sec. The two BLE
  schedules drifted by about 28 µs/sec. These are bench measurements and
  depend on phase, link peers and controller settings. Use controller event
  counters and timestamps to establish a collision before tuning queueing.
- Use bounded EasyDMA for UART00 RX on the nRF54L15. The byte-array mode let
  DMA outrun a software buffer swap at 4 Mbaud. SWD caught received Monitor
  text written across the interrupt stack during the Fold3 reconnect.
  Re-arm RX after a baud change and verify startup, RX errors, live poses,
  and the next reconnect on the actual board.
- Keep timing instrumentation opt-in and preserve legacy trainer, SCI, cues,
  and pose transport when touching RIO. Prefer an exact flashed image and
  recorded build commit for reproductions.

[Nordic BLE scheduling reference](https://github.com/nrfconnect/sdk-nrfxlib/blob/main/softdevice_controller/doc/scheduling.rst) ·
[Age of Information survey](https://arxiv.org/abs/2007.08564)

## Current transport contract

The Mk3 reference uses AUX2/USART3 with nRF54L15 on D6/D7. Start capability exchange at 57,600 baud and select the fastest verified mutual UART rate. Preserve the legacy handshake and recovery fallback. Use bounded DMA and compare fresh UART error counters after boot and reconnect. The 4 Mbaud UART rate is independent of the BLE PHY.

Keep RIO's acknowledged browse/edit transactions separate from latest-value streams. EdgeTX owns model identity, validation and durable saves. The Bluetooth bridge relays the request and reply and keeps Yacht tracking independent. The RIO cue-ID path and the direct Anchor audio path have different buffering and failure modes. Test each individually before running combined load. [RIO development rules](https://github.com/Doncuppjr/rio/blob/main/AGENTS.md)
