# A6-Y edge dock 3 / unpowered fit study

![Case study](Edge.png)

This study leaves the A6.1 top-pad PCB and disabled charger unchanged. No new Gerbers. Use printed dummies only. The mock PCB has simplified component blocks. No wire routing, restraint, real contacts or sealing is modeled. The STEP shows free arms, intentionally intersecting the PCB by 0.20 mm per side. Use this dock with this case only.

## Print and try

1. Print Print-kit.stl in mm, six bodies as placed. Try PETG, 0.4 mm nozzle, 0.1 mm layers. Support the underside of the two projecting round dock tips locally. Clear all debris and avoid fusing arms to guards. The shallow groove roof bridges 3.8 mm. Individual STLs are included.
2. With the antenna notch away from you, place the 22 x 14.5 x 3.9 dummy pack across the rear, 8.5 mm from the PCB antenna end. Rest the board on both ledges. Place the radio block over the notch on its two runners. Check the flat lid seats without pressure. Use removable tape away from guides or tiny spots of removable adhesive on the rim for this dry trial.
3. Turn the tracker so its rear enters first, groove down. Seat flat against the backstop. Try a washable marker on the dummy edge to inspect wipe. Check for rocking, board lift, sticking, uneven engagement and arm set after 10 and 100 cycles. Nominal outer size 25.2 square leaves only 0.2 mm total before one inch. Measure including flash. The 0.2 mm board float per side can consume all nominal spring preload. Center the board and test both extremes before specifying retention.
4. CAD checks cover watertight meshes, nominal component envelopes and centered insertion every 1 mm over 30 mm. No force, print tolerance or durability validation. The rounded plastic tips simulate motion only. The first 1 mm of rear board edge is unplated. Inspect this transition for snagging.

## Fabricator review before any layout change

[Marked drawing](Edge-DFM.svg). [JLCPCB](https://jlcpcb.com/help/article/pcb-design-instructions-for-edge-plating) offers ENIG side plating with a drawing and order remark. [PCBWay](https://www.pcbway.com/pcb_prototype/PCB_Sideplating.html) also describes side plating. Ask both to confirm this exact two-net geometry on 0.8 mm four-layer stock and price 5 and 10 against the same board without side plating. Request a coupon with the same edge process before assembling radios. Ask whether selective hard gold is possible on the vertical faces and at what cost. ENIG sliding life is unknown.

Reserve top and bottom wrap and pull back unrelated copper on every layer per approved rules. Review R2/R3, sensor placement, UART clearance and ground return before routing both assembly variants. Recheck DRC and electrical isolation. Validate actual spring geometry, travel, edge finish, resistance during motion and after repeated use. Use independent seating and polarity detection with normally off current-limited power. Keep Anchor out of this dock.

## Moisture

Open rear windows expose the interior. No ingress rating. Keep dry. For a later sweat-resistant version, prototype bonded internal dams around each contact recess and seal the lid perimeter, keeping sealant off the wipe faces and clear of the battery. Check dye ingress on empty shells before installing electronics. Verify material and adhesive compatibility, battery clearance, lead bends and enclosure retention separately.
