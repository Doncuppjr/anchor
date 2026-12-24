# A6 • Yacht and Anchor

**Engineering review only. No prototypes have been built or tested.** Open Yacht.kicad_pro inside the desired assembly directory with KiCad 10. Each copy includes its own symbol and footprint libraries. Both have the same physical board. Keep copper and mask changes synchronized and repeat the layer comparison before ordering. The local review bundle includes the vendor model and fit studies. For GitHub copies obtain the model directly from Holyiot and place 26001-A.step beside the PCB for 3D viewing.

## Prototype and manufacturing files

**[A6.2 is the latest routed side-contact study](A6.2/README.md).** Use the [plating drawing](A6.2/Edge-DFM.svg) with the [Yacht plots](A6.2/A6-Y/CAM-review/) or [Anchor plots](A6.2/A6-A/CAM-review/). Vendor approval and physical tests are pending.

[Current clearance drawing](A6.2/Clearances.svg) · [Current PCB](A6.2/A6.2-top.png) · [Case and dock](Edge3/README.md)

The original A6-Y and A6-A directories and the electrical details below document the earlier A6.1 top-pad design. Keep those files separate from A6.2.

![Edge3 case and dock](Edge3/Edge.png)

- [Edge3 print instructions](Edge3/README.md) ? [Six-part print kit](Edge3/Print-kit.stl) ? [Assembly STEP](Edge3/Assembly-relaxed.step) ? [Selective plating inquiry drawing](Edge3/Edge-DFM.svg)
- [A6.1 Yacht CAM review](A6-Y/CAM-review/) ? [BOM](A6-Y/A6-Y-BOM.csv) ? [Placement](A6-Y/A6-Y-Placement-review.csv) ? [Omissions](A6-Y/Omit.txt)
- [A6.1 Anchor CAM review](A6-A/CAM-review/) ? [BOM](A6-A/A6-A-BOM.csv) ? [Placement](A6-A/A6-A-Placement-review.csv) ? [Omissions](A6-A/Omit.txt)

Each CAM folder contains the original A6.1 Gerber layers, job file and drill data. Keep the variant-specific paste file with its own assembly list. These are review plots only. Confirm the edge process, revise the board, rerun checks and regenerate plots before ordering an edge-charging board.

### Rebuilding mechanical models

Use Python with cadquery-ocp, sexpdata, numpy and trimesh. Run from this directory with assertions enabled. Outputs go to build folders in the current working directory.

- Run `python Edge3/make_edge3.py` for the Edge3 fit model and mesh checks in `edge3-build`. It reads the included Yacht PCB and uses a simplified radio envelope.
- Run `python make_assemblies.py /path/to/26001-A.step` with the Holyiot file for the A6.1 Anchor board, Yacht tracker and docked tracker STEP assemblies in `a61-build`. The vendor geometry stays local.

### Earlier fit studies

[Initial pinch](Pinch-test/README.md) ? [Keyed pinch](Pinch-v2/README.md) ? [Original slide dock fit plates](SlideDock/Fit-test/README.md). Keep the matching tracker and dock together for each trial.

## A6.1 top-pad dock

![Slide dock](SlideDock/Dock.png)

[Dock design and fit-test instructions](SlideDock/README.md) · [Dock CAD](SlideDock/Dock.step)

![A6 carrier comparison](A6.png)

| Build | Assembly | Power | Review |
|---|---|---|---|
| A6-Y | 23 SMT placements | 1.85 V TPS7A20185PDBVR | [Schematic](A6-Y/A6-Y.pdf) · [BOM](A6-Y/A6-Y-BOM.csv) · [Omissions](A6-Y/Omit.txt) |
| A6-A | 11 SMT placements | 3.3 V TPS7A2033PDBVR | [Schematic](A6-A/A6-A.pdf) · [BOM](A6-A/A6-A-BOM.csv) · [Omissions](A6-A/Omit.txt) |

Mark the appropriate checkbox on the back after assembly. Use only the matching paste layer, placement table and BOM. Both are single-sided. Do not use a union stencil. Component codes are sourcing candidates. Verify stock, packaging, pin 1 and rotation at assembly review. Placement coordinates use KiCad global millimeters with negative Y. The 0° orientations are local library definitions.

## Shared geometry

23.6 × 23.6 × 0.8 mm FR-4. Four layers with front signal and ground, In1 ground, In2 VDD_NRF and back signal and ground. Minimum design track and clearance 0.10 mm. Vias 0.45 / 0.20 mm. Confirm fab stack, solder mask and router tool radii. Holyiot 26001-A is centered on the front edge. Nominal module width leaves 6.8 mm of board on each side. The 10.8 × 3 mm open notch excludes the antenna from the carrier. An all-layer 12 × 3 mm keepout extends to both sides. Keep wires, metal, cell and fixture hardware out of this region.

The 26001 A/B datasheet printed pages 5–7 give the module dimensions and pin map. We inferred host lands with extra toe length for castellations. Verify against a real part and recommended host footprint, especially the inner row and eight bottom contacts. Page 8 recommends antenna overhang but refers to a different part in the text. No numeric minimum lateral ground or battery spacing is established. The page 9 voltage table includes negative minima and cannot establish usable operating voltages. Confirm both rails with Holyiot. The RF setback, host pattern and routing require prototype review.

## A6-A radio harness

Top side up, antenna at top. Read the five large pads left to right. Wire by signal, not by assumed connector order. Pad size 1.32 × 1.80 mm at 1.77 mm pitch. Provide strain relief. Ensure radio I/O is inactive when the module is unpowered and measure backfeed and transients.

| Pad | Carrier | Holyiot pad | TX16S Mk3 AUX2 reference |
|---|---|---|---|
| J4 TX | P2.08 through R10 33 Ω | 11 | PB11 RX |
| J5 G | Ground | 23, 36 | Ground |
| J6 RX | P2.07 through R11 0 Ω | 28 | PB10 TX |
| J7 EN | P1.04 through R12 0 Ω, R13 47 kΩ pull-up | 18 | PE6 active low |
| J8 5V | R9 0 Ω to SYS / U4 input | — | Regulated 5 V |

EN is a firmware input. It does not disconnect power. Use 3.3 V logic only. Omit battery, dock connection, IMU, magnetometer, sensor support and charger circuit. Verify R9 and U4 before applying power. Never fit the BMM350 on this build. Use a carrier-specific board definition with the module's clocks and no XIAO-specific circuitry assumed. Configure UARTE00 and start at 57,600 baud. Test negotiation to 4 Mbaud, active-low enable, repeated resets, fallback, DMA errors and full-duplex traffic under BLE load. Scope both ends on the actual harness and tune R10 if needed. No A6 firmware build or radio test yet.

## A6-Y tracker

Leave R9–R13 open. Do not attach the radio harness. Fit U2 LSM6DSV16X, U3 BMM350, the sensor passives and U5 BQ25185. SPI MOSI/MISO/CS/SCK use P1.05/06/07/08 with INT1 P1.13. SDA/SCL/IRQ use P1.10/11/12. J1/J2/J3 are cell positive, negative and thermistor. TP5/TP6 are the left ground and right dock input sliding pads. TP1–4 are SWDIO, SWDCLK, reset and VDD reference on both builds.

Charging is intentionally inhibited by R7. Keep R5, R6, R8 and C24 unpopulated. Start with a battery simulator. Verify rail startup, ripple, sensor supply and current, heading drift and RF behavior. Validate protected cell, thermistor, charge programming, safety timer and fault behavior before enabling charging. The 65 mAh LP351420 pack, insulator, case and Anchor harness are separate mechanical items outside the SMT BOMs.

The nominal 25.0 × 25.0 × 8.95 mm case uses 0.5 mm walls, 0.2 mm board clearance per side and a 22 × 14.5 × 3.8 mm maximum pack. The pack starts 5.5 mm behind the notch. Allow 0.6 mm expansion pending cell approval. The module has 0.35 mm nominal lid clearance. Verify molding tolerances, probe travel, retention, lead bend/slot, insulation and swelling. Wires and retainers are omitted. Anchor fit is bare PCBA only. Confirm radio installation and antenna clearance in each radio.

## Validation

KiCad 10.0.9 reports zero ERC and DRC violations, unconnected pads and schematic mismatches under the included rules. Review ignored checks in each report. Compared plotted geometry for four copper layers, both masks, both legends and Edge.Cuts. Checked top paste flash centers against every fitted pad (111 Y, 59 A). Open CASCADE checked fit envelopes and STEP reimport. Neither physical fit nor 4 Mbaud, RF, charging or heading performance is verified.
