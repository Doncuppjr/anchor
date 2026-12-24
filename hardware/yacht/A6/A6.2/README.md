# A6.2 | Edge3 side contacts

**For feasibility and price review only. Charging remains inhibited.** This revision supersedes A6.1 for the side-contact study. Select the complete A6-Y folder for Yacht or A6-A for Anchor. Use KiCad 10 with the included project, libraries and custom rule file. The optional Holyiot 26001-A STEP is supplied separately by the module vendor.

## Mechanical fit and board views

![Edge3 clearances, mm](Clearances.png)

[Zoomable clearance drawing](Clearances.svg) · [Edge3 assembly STEP](../Edge3/Assembly-relaxed.step) · [Printable parts](../Edge3/README.md)

![Tracker tray, board and dock](../Edge3/Edge.png)

The fit study uses simplified envelopes. The 5.50 mm dimension is a physical gap from the notch to the cell, not a verified RF minimum. The case measures 25.20 mm square before printing tolerances. Board retention and contact force require physical checks.

### A6-Y bare PCB, component side

![Bare PCB top view from KiCad](A6.2-top.png)

[Selective plating drawing](Edge-DFM.svg) · [Yacht schematic](A6-Y/A6-Y.pdf) · [Anchor schematic](A6-A/A6-A.pdf)

## Fabricator discussion

Quote 10 four-layer 23.60 x 23.60 x 0.80 mm FR-4 boards. Include the drawing with the Gerber and drill files in the chosen CAM-review folder. Standard plots alone do not specify metallization of the routed side walls. Preserve the finished outline. No bevel or castellations. Plate only the two indicated side segments and keep panel tabs, burrs and solder off their wipe paths.

| Component view, antenna up | Left, TP5 | Right, TP6 |
|---|---|---|
| Net | GND | DOCK5, nominal 5 V input |
| X from left edge | 0 | 23.60 mm |
| Y from antenna end | 17.60 to 22.60 mm | 17.60 to 22.60 mm |
| Center in KiCad | 100.20, 120.10 | 123.80, 120.10 |

The outer copper and mask apertures are 0.80 x 5.00 mm, centered on the routed outline. Each leaves 0.40 mm on the board and extends 0.40 mm beyond the outline in CAM. Opposing lands on each edge are joined by a separate via even before plating. No stencil openings on the contacts. Keep the two nets isolated. The inner fill boundaries step back 0.90 mm locally. The custom edge-clearance rule permits 0.41 mm overrun only on TP5 and TP6 pads. Other features retain the project edge rule.

Confirm required wrap, mask, routing tolerance and clearance to nearby unrelated copper, especially the TS trace and J8 radio supply pad on the right. J8 comes within about 0.61 mm of the finished side. Advise whether selective hard gold is available on vertical faces, what finish and thickness suit repeated sliding and sweat exposure, and the cost difference versus plain boards. No finish or lifetime is qualified yet.

## Prototype checks

KiCad 10.0.9 reports zero ERC messages, DRC violations, unconnected pads and footprint errors for both variants under the supplied rules. See individual reports for ignored checks. Shared copper, mask, legend and outline plots match between variants. Paste geometry matches the previous assembly-specific plots. Use only the BOM, omission list, paste and placement file for the chosen assembly.

The Edge3 dock tip center at 20.10 mm matches the midpoint of the contact when the PCB is centered. The 1 mm unplated lead-in and the 0.20 mm lateral PCB float need physical checks. A continuity measurement between top and bottom alone cannot establish side coverage because the vias already connect them. Inspect both faces and probe the vertical surfaces directly on a bare board. Verify isolation before assembly. Test actual spring contact resistance and wiping wear on an unpowered coupon.

No battery or live dock testing has been performed. Keep R7 fitted on Yacht and leave charging inhibited pending cell, temperature, timer, polarity and fault validation. Require independent seating and polarity detection and normally off current-limited dock power. Anchor shares the physical contacts but omits the charger and battery. Cover the contacts on Anchor and never dock it. Confirm RF, heading and sensor behavior on hardware.
