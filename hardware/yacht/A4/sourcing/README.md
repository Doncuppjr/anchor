# Five-board assembly request

Quote five matching boards from the parent directory Gerbers-review.zip. Use the corresponding BOM and centroid pair in this folder. All counts in the vendor BOMs are per board. The consolidated file gives net five-board quantities without setup loss. JLC part numbers are candidate catalog matches, not inventory confirmations. Please list minimum buys, attrition, substitutions, X-ray and any tooling separately. No substitution without approval.

- Single design, 23 × 21 mm, four-layer 0.8 mm FR-4, green mask, white legend, ENIG, lead-free. Through-vias only. Confirm actual stackup and 50 Ω RF line geometry with engineering before fabrication.
- One-sided top SMT. 45 fitted components per board, 34 distinct lines, 225 placements total. DNP C25, C26, R5, R6 and R8. Do not apply paste on empty sites. J1–J3 and TP1–TP6 are copper pads. No header, battery, thermistor, enclosure, programming, fixture or shipping included in the board-only comparison.
- Keep R7 populated. Charging is intentionally disabled. For pricing only, C24 uses a readily specified 51 pF ±1% alternate to the 50 pF design target. Engineering approval required before fitting. Verify effective capacitance, crystal loads and ESR, RF passives, exposed-pad stencil and orientation before assembly. Nordic and Johanson entries listed under generic JLC assembly codes require original manufacturer and package confirmation.
- The schematic and placement package in the parent directory are authoritative for connectivity and geometry. Refer to the [engineering notes](../README.md) for commissioning constraints. No board has been validated on hardware.

## JLCPCB stock comparison on 2026-12-21

Use JLCPCB-stock-quote.csv with JLCPCB-CPL.csv for quotation only. This separate variant preserves the original design files. JLCPCB-line-prices.csv gives USD line totals including vendor quantity allowances. JLCPCB-lots.csv separates calculator results from projections. These are three independent quotes, with no stock reserved. Standard assembly uses JLCPCB rails at 71 x 71 mm billing size. Normal turnaround shown was three days for fabrication plus three to four for assembly.

All three prices cover only 44 of 45 placements. U1 (Nordic NRF54L15-QFAA-R, C42458750) was short the full quantity. Never release this partial quote for fabrication. Projections add the displayed unavailable U1 line, one $1.55 feeder, $0.08 SMT and $0.83 inspection per board. Actual X-ray tiers may change. No allowance for special sourcing, extra processors, consignment, duties, delivery, or taxes. No battery or enclosure.

- ANT1 uses the identical Johanson MPN under C17531353. D2 uses the QYL ordering suffix. C3, C13 and D1 use the matched catalog IDs.
- C1/C2 use 2.2 uF Murata 4 V X6S, same 0201 size and +/-20% tolerance. Check effective capacitance under bias on each rail against Nordic guidance before release.
- C5 and C12 use 0201 Yageo X7R +/-10% at 25 V and 16 V respectively. Same nominal values. Verify DC bias and impedance.
- C9 uses Murata GJM 2 pF 25 V C0G, W tolerance. Check RF matching and antenna performance with the pack and case installed.
- C24 uses 51 pF +/-2% C0G **only as a cost proxy**. This differs from both the baseline quote alternate and TI's 50 pF ISET recommendation for low charge currents (https://www.ti.com/lit/ds/symlink/bq25185.pdf). Retain 50 pF for engineering review. Charging remains disabled. Validate before release.

### Ten-board sourcing update

JLCPCB Global Sourcing listed the same QFN48 silicon as NRF54L15-QFAA-R7 via Element at $53.54 for 10 on 2026-12-21, with 8–18 business days indicated. Use JLCPCB-QFAA-R7-quote.csv with the unchanged CPL for this inquiry. U1 intentionally has no library ID pending association with sourced stock. Do not omit U1 or use the -R library code for the -R7 quote. No inventory reserved. The earlier ten-board projection used the unavailable -R price and is superseded by this sourcing scenario.

The 33-line PCBA subtotal of $253.23 plus processors comes to $306.77 before extra assembly fees. Allowing the same $10.65 in estimated U1 placement, feeder and inspection charges gives $317.42 before shipping, taxes and any other sourcing costs. A turnkey vendor total is pending. All engineering holds above still apply.

The front legend reads A4 and the back reads YACHT A4. See [the two legend crops](A4-silkscreen.png) rendered from Gerbers-review.zip, viewed from the respective sides. Change both labels when revising the PCB. The R7 packaging choice does not change the PCB revision.
