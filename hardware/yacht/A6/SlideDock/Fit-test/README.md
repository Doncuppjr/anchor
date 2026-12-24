# A6.1 • plastic fit test

![Print plate map](Print-map.png)

All dimensions are mm. Use only plastic dummies. No live battery, wiring, contacts or powered electronics. The dock has solid guide pins and a solid back in place of the charging hardware. The case, key interface, slide travel and occupied dock footprint are the dimensions being tested. This kit does not check electrical contact force.

## Printing

Use plates 00, 01 and 02 at 100% in the supplied orientation. Load each multi-body STL as a single plate and keep all shells. Parts and Gauges contain the same pieces for reprints. Use plate 03 or 04 only as needed. The optional integral dock has undercuts and may require supports.

For FDM start with PLA, a 0.2 or 0.25 mm nozzle, 0.10 mm layers, thin-wall or variable-width perimeters and no supports on the numbered plates. A 0.4 mm nozzle is worth trying if the slicer shows the continuous 0.5 mm tray walls, board ledges, small registration ribs and both keys. Avoid a raft. Use a small external brim for the tall keys if needed. Clean the brim and any first-layer flare before judging fit. Keep the 0.60 mm lid and 0.80 mm fork flat. Measure thickness first.

## Run the trial

1. Print 00 first. Put the two T-heads through the wide parts of the one-notch gauge, wide key on the left, then move the stems down the narrow slots. Check each post separately. Two and three notches indicate extra clearance of 0.12 and 0.22 per side. Use the tightest gauge that moves without bending. One notch corresponds to the standard lid, two to plate 03 and three to plate 04. Lid IDs are zero, one and two small cutouts along the antenna edge.
2. Print 01. Put the dock flat with the round bosses up and the wide rectangular hole on the left. Slide the wide and narrow keys stem-first into their holes from above. Put the fork around both stems with its tines pointing toward the near edge. The fork sets the 0.8 gap under the heads. Center both stems, hold the heads flat against the fork and secure the stems at the back with a tiny spot of plastic-compatible adhesive. Keep glue out of the working gap. Withdraw the fork once set. The stems should end flush with the underside. If the stems bind in the dock, dress only the mounting holes.
3. Try the lid alone. Put the wider opening over the wider post. Both round bosses must enter the edge windows. Press down and slide until the stems stop, about 2.8 mm. Reverse before lifting. The solid bosses deliberately stop short of the board. Expect some play without spring preload.
4. Print 02. Place the open tray with the two short internal ledges farthest away. Put the cell dummy across the rear of the long side ledges, between them, leaving the front antenna end empty. Center the 23.6 square dummy PCB on the ledges with the notch away from you and the small oval wire slot to the right. The printed cell includes 0.1 bedding. Its top should be 0.8 below the board underside before any separator is fitted.
5. Lay the radio block across the two low parallel ribs, centered and flush with the notched PCB edge. The ribs and 1.7 block together model the 1.9 installed height. Tack in place if needed. The small blocks on the dummy represent the main chips only. The standard lid goes on with the wider T opening on the left, T crossbars toward the antenna, left contact window closer to you. Tape the lid temporarily at the sides, clear of the slide path. Do not permanently seal the case.
6. Flip the tracker face down about its left-to-right axis. Align as in step 3 and slide the tracker toward its antenna end. Check for skew, binding, scraping, lid bow and lifting. Run ten insertion cycles. If it sticks, note whether the bare lid also sticks. Use the alternate lid before changing global scale.

## Record the fit

Measure the as-printed tracker in X and Y, both alone and seated. The design is 25.0 × 25.0 × 8.95 and the seated stack is 25.0 × 25.0 × 15.55, with 0.2 nominal play vertically. Aim for less than 25.4 in both lateral directions. Note any tape thickness. Record printer, nozzle, material, measured lid and fork thickness, best gauge, travel, lateral play, and any rub marks. The model omits the battery leads, separator, retention hardware and small passives. This test cannot validate cable fit, real component tolerances, RF, charging or durability.
