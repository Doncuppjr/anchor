# A6 bench slide dock v2

![Fit test](Pinch.png)

Print Print-both.stl in mm as placed, without supports. Try PETG, 0.2 mm layers and four walls. Solid plastic blanks only. No cell or power. The tracker prints upside down. Turn the groove down and to the left looking into the mouth. Slide flat until flush with the backstop. Remove by gripping the exposed sides between the tips and guides.

## Why these changes

[Motorola Vertex Standard desktop charger, section 4.1](https://docs-be.motorolasolutions.com/bundle/28455/raw/resource/dede/68012001067-DA_dede_Vertex_Standard_Multi_Unit_Charger_User_Guide.pdf#page=8) locates the battery on raised rails before full contact. [Early WHOOP, page 6](https://fccid.io/m/1a8363eda4013d1ebb3b472a83eb17b064bf37bc4caac781d65344e7801e15e6.pdf#page=6) slides the pack over side slots to engage side contacts. Neither establishes durability of a plated PCB edge.

* Rounded entry guides and a 3.4 x 0.8 mm rail fit a 3.8 x 1 mm offset groove. The extra 1 mm under the mockup preserves the original internal allowance. Compare comfort against v1 before freezing the tracker. No loose keys or magnets.
* Tip center moved from 14.4 to 3.5 mm from the stop. At nominal width, first touch occurs about 4.42 mm before seating including the round lead-in. Each arm opens 0.20 mm. Outer guards leave 0.55 mm travel at rest. Actual stiffness, creep and wear remain unmeasured.
* [Motorola troubleshooting](https://docs-be.motorolasolutions.com/bundle/18282/raw/resource/nlnl/MN003509A01_AF_multilingual_Multi_Unit_Charger_PMPN4156_User_Guide.pdf#page=40) identifies contamination and corrosion. Open sides and floor slot give cleaning access. Keep the dock dry and clean sweat off the tracker before insertion.

## Bench checks

CAD checked watertight meshes, centered flat travel in 1 mm steps from 29 mm out to seated, no rigid interference and intended tip interference only in the last 4 sampled mm including seated. At 25 mm out, yaw 90/180/270 and a face flip interfere with the key at nominal height. Tilting or lifting bypasses it.

1. Measure the 23.6 mm band and 23.2 mm free gap. Check for fused arms and first-layer flare. Stop if binding. Try all wrong orientations gently and note any bypass.
2. Mark the band with washable ink. After 10 and 100 cycles inspect both tracks, return gap, cracking, force changes, rocking and access for removal. Reject scraping along the full length or permanent arm set. Repeat after an overnight dwell.
3. Before electrical design release, test a real 0.8 mm edge coupon with a lateral-rated spring or rolling contact, verify vertical overlap at tolerance extremes and log continuity during wiggle and withdrawal. Keep retention independent. Confirm isolated edge plating, finish and wear with the fabricator. Keep metal away from the antenna and verify compass behavior.

A6.1 has top pads. This is a proposed mechanical interface only. Require independent seating and polarity checks, normally off current-limited dock output, fault tests and validated cell charging before live use. Keep Anchor out of the charger.
