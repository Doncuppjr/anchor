# A6.1 • slide dock

**Unpowered fit prototype.** The dock is a mechanical holder with contact envelopes. The actual spring contact SKU, controlled 5 V source, seated switch and cable strain relief are pending. The A6-Y charger is inhibited. Never put the Anchor assembly on the dock. Use a dedicated closed case for Anchor.

![Contact face, mating face and docked stack](Dock.png)

## Engagement

Lay the dock with its two raised insulating sleeves facing up. Align the wide and narrow T-heads with the corresponding entry windows. Press the tracker contact face down, then slide the tracker 2.8 mm toward its antenna end. The stud necks stop at the ends of the narrow slots. Press lightly and reverse the slide to release. The heads oppose lifting. Sliding retention relies on friction, with no latch, magnets or guaranteed shock rating.

The tracker is 25.0 × 25.0 × 8.95 mm. The base is 24.7 × 19.4 mm. Together they occupy 25.0 × 25.0 × 15.55 mm including the nominal compression gap. The cable exits under the base and is excluded. Require finished maximum width and depth below 25.4 mm including flash and assembly offset. Target ±0.10 mm on outer dimensions and verify every prototype. The narrower dock is inset 0.15 mm per side at nominal alignment.

## Contact coordinates

All dimensions in mm. View the component side of the tracker with the antenna at the top. Measure x right and y down from the upper left corner of the **25 mm shell**. The standalone dock face is mirrored when turned over. Follow the STEP assembly before wiring.

| PCB contact | Pad center | Entry tip | Seated tip |
|---|---|---|---|
| TP5 ground | 1.80, 16.05 | 1.80, 14.65 | 1.80, 17.45 |
| TP6 DOCK5 | 23.20, 14.15 | 23.20, 12.75 | 23.20, 15.55 |

Both exposed top copper pads are 1.50 × 5.00 with no paste. Contact slots in the lid are 1.80 × 5.20. The right pad sits 1.9 mm farther forward. The positive input routes through the existing D1 protection and D2 series diode. The radio harness 5 V pad is separate. The soldered board BOMs are unchanged.

## Mechanical parts and constraints

- One tracker tray and lid, one dock body and cover. Use nonconductive material. Print in mm with a process capable of 0.5 mm walls, 0.26 mm guide walls and undercut heads. Inspect thin sections and depowder or clear all bores. The STEP files are the dimension masters. The STL files are for fit trials. With cadquery-ocp installed, run make_dock.py to regenerate these parts.
- Two spring-loaded contacts qualified for wiping. Model envelopes are Ø1.36 × 3.55 barrels in Ø1.48 bores, Ø0.70 rounded plungers in Ø0.92 guides. Loaded reach from barrel face is 3.35. Model shows compressed position only. Select or redesign for actual force, stroke, side load and termination. Guide OD 1.44 leaves 0.18 per side in lid. Check accumulated registration error. Nominal pad edge allowance with Ø0.70 tip is 0.40 lateral and 0.75 longitudinal at travel ends.
- Route two insulated leads in the rear channels through separate Ø1.22 exits. Check termination clearance, insulation, cover bond and strain relief. Leads and adhesives are omitted. Use a removable fixture for initial trials. The shell needs a validated lid attachment and pack retention. Board ledges support contact loading outside the cell envelope.
- Compare prototype ENIG wear with selective hard gold for repeated wiping. Check debris, sweat ingress, accidental bridges, insulation to underlying components and resistance after cycling. If necessary, revise to enclosed contact wells before wear testing on a person.

## Checks and release gates

Open CASCADE reimported the exported STEP assemblies. Checked insertion of the body through the lid at 10 heights and nominal loaded sliding at 15 positions from 0 to 2.8 mm. Simplified component and contact envelopes exclude compliance, tolerances, free plunger extension, wires, fatigue and abuse. No impact or thermal testing has occurred.

1. Fit blanks without a cell or external power. Inspect engagement, alignment in both directions, lid flex and support clearance. Measure force and release travel. Verify incorrect orientation cannot energize either pad.
2. Keep contacts de-energized until full seating. Design and test the normally-off interlock, current limitation and short protection before powered use. Do not infer ground-first sequencing from staggered pads. Verify continuity, polarity, isolation and break-before-release with a dummy load.
3. Use a battery simulator and validate the A6-Y charging circuit separately before connecting a live cell. Confirm cell approval, temperature sensing, charge settings, protection and termination. Do not bridge the enable link to bypass validation.
