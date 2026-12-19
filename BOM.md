# ANCHOR bill of materials

The original TX15 assembly uses XIAO nRF52840. The current reference Mk3 assembly uses XIAO nRF54L15. Match each harness and image to the radio and board revision.

| Qty | Part | Specification and source |
| ---: | --- | --- |
| 1 | Seeed Studio XIAO nRF52840 | Standard XIAO BLE, SKU `102010448`. The [non-Sense board](https://www.seeedstudio.com/Seeed-XIAO-BLE-nRF52840-p-5201.html) is sufficient for the bridge application. The [XIAO nRF52840 Sense](https://www.seeedstudio.com/Seeed-XIAO-BLE-Sense-nRF52840-p-5253.html), SKU `102010469`, is an alternative and was used for the TX15 hardware validation. |
| 1 | TX15 harness housing | Five-position **JST GH-compatible**, **1.25 mm pitch**, from the [specified GH housing and wire kit](https://www.amazon.com/dp/B0F9NT8LQW). [JST GH series reference](https://www.jst-mfg.com/product/index.php?lang=2&series=105). |
| 5 | Pre-crimped silicone leads | Use the GH-compatible leads from the same kit for TX, RX, active-low enable, ground and module power. |
| 1 set | Insulation and strain relief | Insulate the soldered leads and secure the module and harness inside the radio. |

## Original TX15 connections

| TX15 signal | XIAO connection |
| --- | --- |
| UART4 TX (`PB9`) | `D7` / `P1.12` RX |
| UART4 RX (`PB8`) | `D6` / `P1.11` TX |
| Module enable (`PH11`, active low) | `D0` / `P0.02` |
| Ground | `GND` |
| Module power | Measure the radio's supply rail and verify the XIAO input it feeds using the [Seeed power and pinout guide](https://wiki.seeedstudio.com/XIAO_BLE/). |

The table gives signal names. Check their contact positions, supply voltage,
and ground on your TX15 revision before inserting the crimp contacts. Use
3.3 V UART logic and a common ground. Choose the intended power source before
connecting the module.

## Assembly photos

<img src="docs/images/nordic-tx15/tx15-aux-uart4-installation.jpg" alt="Nordic ANCHOR installed inside the TX15 beside the AUX-UART4 connector" width="460">

The harness plugs into the TX15 connector marked `AUX-UART4`.

<img src="docs/images/nordic-tx15/xiao-nrf52840-wiring.jpg" alt="Underside of the XIAO nRF52840 with five soldered harness leads" width="460">

The XIAO underside shows where the five harness leads attach.

<img src="docs/images/nordic-tx15/gh-harness-connector.jpg" alt="Close-up of the five-position harness housing and crimped leads" width="460">

The five-position GH-compatible housing with the leads installed. Use the signal table above to verify your harness.

## Firmware

The original XIAO nRF52840 application target is `xiao_ble/nrf52840`.
It compiled with nRF Connect SDK 3.3.0 and the control and short-connection-interval
profiles. The [bench-validated Sense procedure](platforms/nordic-nrf52840/docs/XIAO-VALIDATION.md)
covers the TX15 wiring, the 875 µs link and the custom module-update bootloader.
Use that procedure for the reference Sense build.

The companion tracker materials are in the [YACHT BOM](https://github.com/Doncuppjr/yacht/blob/main/BOM.md).

## TX16S Mk3 reference

Use a XIAO nRF54L15 as ANCHOR connected to AUX2/USART3. On the Mk3 reference, USART3 TX (PB10) goes to XIAO D7/RX and USART3 RX (PB11) goes to D6/TX. The Mk3 AUX2 enable is active low on PE6 and the firmware uses XIAO D0 as module enable. Confirm the signal and power assignment on the specific harness before wiring. Use common ground, 3.3 V logic and the intended board power input. The non-Sense XIAO nRF54LM20A is an alternate Mk3 bench board. Fit the correct antenna for the selected board and RF configuration. [XIAO nRF54L15 pinout](https://wiki.seeedstudio.com/xiao_nrf54l15_sense_getting_started/) · [EdgeTX Mk3 target definition](https://github.com/Doncuppjr/edgetx/blob/main/radio/src/targets/tx16smk3/hal.h)
