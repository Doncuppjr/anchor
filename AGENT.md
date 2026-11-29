# ANCHOR repository guide

ANCHOR is the Bluetooth trainer bridge for EdgeTX. YACHT is the separate head
tracker. Keep SCI enabled on supported firmware and verify the actual
connection interval when testing the link.

- Use nRF Connect SDK 3.3.0 with its toolchain active.
- Build with `make build BOARD=xiao_ble/nrf52840` or
  `make build BOARD=xiao_ble/nrf52840/sense`.
- Run `make test` for the trainer decoder. The Nordic directory also has
  DFU package validation and tests for the Bluetooth uploader.
- Distribute firmware as CI artifacts or release assets. Keep generated
  binaries out of Git history.
- Use 3.3 V UART logic and cross TX/RX. On TX15, PB9 is UART TX, PB8 is UART
  RX and PH11 is active-low module enable. Check the hardware revision.
- Preserve USB UF2 recovery and TX15 UART DFU. Package application HEX for
  Nordic DFU. Bench-check trainer frames, reconnect and update completion
  before claiming hardware validation.
- Use focused branches and review builds before merging to main.
- Preserve attribution and license notices. BTWifiModule is a protocol
  reference. Do not copy it into this repository.
