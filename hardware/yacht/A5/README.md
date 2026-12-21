# YACHT A5 · Raytac P15

**Routed prototype for review. Unbuilt. Charging disabled.** This variant trades board length for antenna ground clearance. A4 remains available separately.

![Board and stack](Fit.png)

Open Yacht.kicad_pro in KiCad 10 with the adjacent project libraries. [Schematic](Yacht.pdf) · [Fit model](A5-envelope.step) · [Population](BOM.csv) · [Gerbers and drill](Gerbers-review.zip)

## Radio and size

The [Raytac AN54LV-P15 integration guide](https://www.raytac.com/download/index.php?index_id=84) gives the antenna layout guidance and the pad 46 ground detail. The two side margins run along the **same** edge of one integrated antenna. With a 6.4 mm module, 15 mm on each side and 0.25 mm edge clearance at both ends, 36.9 mm is the nominal minimum board span for this layout. A5 uses 37.6 mm for 15.35 mm per side before fabrication and placement variation. The 20.5 mm depth accommodates the cell and wire exit. This is a compact candidate, not a measured RF minimum.

Keep the 6.4 × 3.05 mm antenna region clear on every copper layer except the required pin 46 return. Maintain the 2.05 mm nominal setback to the maximum pack outline. Keep foil, wires, fasteners, conductive coatings and magnets away. Use a nonconductive lid. Compare packet loss, RSSI and reconnects with a reference P15 at fixed power, PHY, range and orientation across the BLE band. Repeat with cell, closed case, worn on the head and turned through 360 degrees. Check the weakest orientation before reducing the outline. Module approvals alone do not establish final device compliance.

## Power and commissioning

U4 is [TPS7A20185PDBVR](https://www.ti.com/lit/ds/symlink/tps7a20.pdf#page=6) in DBV. At 1.85 V ±40 mV under the specified static conditions (including input at least 2.15 V and load 1–300 mA), the calculated range is 1.810–1.890 V. The low end clears the 1.75 V radio startup requirement by 60 mV versus 10 mV with 1.80 V. Both ends have 90 mV to the [BMM350](https://www.bosch-sensortec.com/en/products/motion-sensors/magnetometers/bmm350) 1.72–1.98 V supply limits. This budget excludes distribution loss, transients and sub-mA operation. Check effective C19/C20 capacitance with bias, tolerance and temperature against TI requirements. Check C18 against Bosch reset requirements.

1. Start with a current-limited battery simulator on J1 positive and J2 ground. Verify polarity, shorts, SYS and VDD before connecting a protected cell. Scope U1 and U3 locally during cold starts, sleep, radio bursts, sensor reset, low battery and dock changes. Verify reliable boot and margin at temperature.
2. TP1–4 carry SWDIO, SWDCLK, reset and 1.85 V reference. Use TP5 ground. Adapt firmware for P1.05/06/07/08 MOSI/MISO/CS/SCK and P1.13 IMU interrupt. P1.10/11/12 are SDA/SCL/magnetometer interrupt. Configure X1 for 9 pF load accounting for stray capacitance. Check LF startup, SPI, I²C edges and interrupt timing.
3. Measure heading bias versus load, radio activity and pack placement. Calibrate in the final enclosure and check drift over a flight session. Measure runtime with the actual connection interval.
4. TP6 is the 5 V dock contact. R7 inhibits charging. Leave R5, R6, R8, C13 and C24 open. Keep the dock disconnected from a live pack until [BQ25185](https://www.ti.com/lit/ds/symlink/bq25185.pdf) programming, input protection, cell limits, external thermistor at J3, fault handling, termination and safety timer are verified with a simulator. Do not enable charging by simply bridging R8.

## Mechanical and assembly review

The [65 mAh LP351420](https://www.lithium-polymer-akkus.de/wp-content/uploads/2021/09/Lithium-Polymer-Akkus-LP351420-3.7V-65mAh.pdf) sits below the board. The STEP file contains 30 simplified solids including separate tray and lid. The 0.6 mm cell allowance needs supplier confirmation. Verify expansion, insulation, retention, case stiffness and lid clearance. Wires, strain relief, attachment features and thermistor are omitted. Check the 1.6 × 2.9 mm unplated routed slot for two insulated leads, bend radius and abrasion. Specify longer leads if needed to reach J1/J2. Test pogo travel through the two 1.56 mm lid openings on 2 mm centers with pads recessed 2.7 mm.

Use 0.8 mm four-layer FR-4, ENIG, top assembly, In1 ground, In2 supply and outer signal/ground. Confirm 0.10 mm rules and 0.20 mm drills with fabricator. Revision appears on back silk. JLCPCB-BOM.csv and JLCPCB-CPL.csv cover 25 fitted positions. Blank codes need sourcing by exact MPN. Recheck catalog matches, stock and P15 packaging before quoting. Verify every custom footprint rotation against the assembler preview, particularly vertical X1, P15 pin 46, U3 A1 and D2 cathode. Review stencil coverage and inspect hidden joints by X-ray.

KiCad ERC and DRC including schematic parity passed under the project rules. See Schematic-check.txt and Board-check.txt for ignored tests. Export checks matched all 125 paste flash centers to fitted pads and checked filled copper polygons in the antenna window at 0.01 mm resolution with the ground connection excluded. STEP solids passed geometry and interference checks. Physical fit, assembly yield, RF and electrical performance remain unverified.
