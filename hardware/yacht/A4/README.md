# Yacht A4 | Routed prototype and stacked fit study

Open Yacht.kicad_pro with KiCad 10.0.9 or later. This is a fabrication review candidate. No order has been placed. No hardware, environmental or RF validation has been performed.

## Fit within 25.4 mm

A4-envelope.step models 50 solids including a removable cover with two contact apertures, tray, insulation, maximum pack envelope, 23 × 21 × 0.8 mm PCB and 45 component envelopes. The solids passed a geometric interference check and the exported STEP file reloaded successfully. Component blocks are approximations. Fit.png shows the relative layout from above.

- Proposed exterior 25 × 25 × 8.6 mm. To remain below 25.4 mm, keep total positive variation and any protrusions below 0.4 mm per axis. Nominal wall, floor and cover thickness is 0.6 mm. There is 0.4 mm clearance per PCB side across the width. Nominal side walls may require molding or a suitable fine-feature process.
- [LP351420 protected pack drawing FD_1420_35](https://www.lithium-polymer-akkus.de/wp-content/uploads/2021/09/Lithium-Polymer-Akkus-LP351420-3.7V-65mAh.pdf) gives 14 ± 0.5 × 21 ± 1 × 3.5 ± 0.3 mm and 8 ± 3 mm leads. The model uses 14.5 × 22 × 3.8 mm and a 2 mm lateral gap to the RF exclusion. Confirm the actual supplier drawing, including PCM position and polarity, before purchase.
- From the bottom up, 0.6 mm shell, 0.1 mm bedding allowance, 3.8 mm pack, 0.6 mm free allowance, 0.2 mm separator, 0.8 mm board, 1.9 mm component cavity and 0.6 mm lid. Verify required expansion allowance and insulation with the cell supplier. Never preload the pouch. Two 1.56 mm openings are centered 2 mm apart with contacts 2.5 mm below the outer surface. Confirm spring probe reach.
- Leave the pack leads toward the J1–J3 edge. PCB-to-wall clearance at that edge is 2.15 mm. Verify bend radii, protection circuit, external temperature sensor, strain relief, bedding, insulation, clip or adhesive retention and goggle mount on a physical fit sample. These are excluded from the STEP solids. The tray and lid define an envelope only. Do not use as production tooling.

## PCB and assembly review

Top-side placement only. Four layers, normal through-vias, 0.1 mm minimum routing and clearance rules, 0.2 mm smallest drill. 95 vias and 391 trace segments. Matched 45 fitted positions against BOM.csv. R5, R6, R8, C25 and C26 are unpopulated. J and TP sites are bare copper features with surface finish. The cell and external NTC are separate from PCBA placements. Confirm exact sourcing codes for passives and crystals, component rotations, QFN paste coverage and via treatment, WLCSP lands, stencil, 0201 capability, panel support and fiducials. Check DNP stencil openings.

Gerbers-review.zip contains four copper layers, masks, legends, top paste, outline, drill and job file. The exported edge coordinates were checked against the 23 × 21 mm target. Placement-review.csv uses absolute KiCad millimeters with Y positive upward. Upper left is (136.25, −95.00). Confirm pick-tape orientation. ANT1 feed left, GND right. D2 cathode left. U2 pin 1 upper left. U3 A1 lower left. Refilling zones and rerunning DRC, schematic parity and ERC returned zero reported violations or opens. Many power pins in the custom library are passive. Review power topology independently. Do not infer RF or functional performance from these checks.

## Charging and commissioning

Charge deliberately inhibited by R7. R8 is an alternative strap. R5 and R6 are absent. LP351420 drawing specifies 13 mA standard charge, 32.5 mA maximum, 4.2 V charge, 0–45 °C charging, and no built-in NTC. Provide compatible external sensing at the pack via J3. J1 is positive and J2 ground. TP5 is ground and TP6 is the current-limited 5 V dock input. Candidate R5 24 kΩ sets 4.2 V and a 100 mA input limit. R6 23.2 kΩ targets 12.93 mA nominal with C24 50 pF. Check six-hour safety timer, charge termination, actual pack limits, temperature faults, ESD and reverse polarity before enabling any charging. Inspect for heating between U5 and the pouch. Validate power first with a current-limited battery simulator. At 80% usable capacity, a four-hour runtime needs average draw no higher than 13 mA.

TP1–4 are SWDIO, SWDCLK, reset and 1.8 V reference. SPI clock P1.08, MOSI P1.05, MISO P1.06, CS P1.07, INT1 P1.13. Compass SCL P1.11, SDA P1.10, interrupt P1.12, address 0x14. Verify interface assignments, ODR, axes, temperature drift, heading with radio active, transient magnetic rejection, return to center and BLE performance with ANCHOR. Use a nonmagnetic dock.

## Component references

- [Nordic QFAA reference 0.8](https://www.nordicsemi.com/Products/nRF54L15/Reference-layout) adapted for A4. Preserve C6 return via pin 32 to exposed pad and bottom-only C9 return. Get the vendor stackup and verify 50 Ω feed. [Johanson antenna](https://www.johansontechnology.com/docs/4417/Antenna-2450AT07A0100001T.pdf) uses a 5 × 3 mm exclusion. R9 starts at 0 Ω. Tune with housing, actual battery, lead dress and head proximity.
- [ST IMU](https://www.st.com/resource/en/datasheet/lsm6dsv16x.pdf) and [Bosch magnetometer](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmm350-ds001.pdf)
- [TI charger](https://www.ti.com/lit/ds/symlink/bq25185.pdf), [LDO](https://www.ti.com/lit/ds/symlink/tps7a20.pdf), [ESD](https://www.ti.com/lit/ds/symlink/esd401.pdf) and [blocking diode](https://assets.nexperia.com/documents/data-sheet/PMEG2005EL-Q.pdf)
