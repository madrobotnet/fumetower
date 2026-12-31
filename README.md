<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="icon/fumetower-dark.svg">
    <img src="icon/fumetower-light.svg" width="220" alt="">
  </picture>
</p>

<h1 align="center">FumeTower</h1>

<p align="center">
  <strong>Activated carbon exhaust tower for 3D printers</strong><br>
  Already venting outside, and the smell still bothers you?
</p>

<p align="center">
  <a href="README.ko.md">한국어</a> · <a href="https://makerworld.com/en/models/3969940">Print files on MakerWorld</a> · <a href="BOM.md">Parts list</a> · <a href="#printing">Printing</a> · <a href="#assembly">Assembly manuals</a> · <a href="#wiring">Wiring</a> · <a href="#firmware">Firmware</a>
</p>

FumeTower is an activated-carbon tower for the exhaust line of a 3D printer. It sits in the hose between the printer and the window. It stands outside the printer, so it holds about 500 g of carbon, or about 1 kg in the XL size. It is made to look at home on a desk.

There is a passive version, which is only the carbon tower, and an active one with a touch screen and a fan that follows the printer: it starts when a print starts and speeds up with the printer's own exhaust fan.

![FumeTower on the left, FumeTower XL on the right](hardware/images/two_sizes.jpg)

The picture is a rendering of the two active towers, FumeTower and FumeTower XL, in the colours of the project files: white body, head and cap, a grey drawer and screen frame, and a stand in rosewood-coloured wood PLA. Each is a fluted body on a stand with four legs, the carbon drawer in its front, a head with a 5 inch touch screen and the fan, and the outlet on top. At the back, the power lead lies in a groove closed by a flush strip, and the plug goes in under the stand.

## Two things the duct needs

**1. An inline fan after the tower.** The tower's own fan helps the air through the carbon. It does not do the work of the whole exhaust. Install an inline fan in the hose between the tower and the window and let it run whenever the printer runs, with both versions of the tower. It also keeps the hose under suction, so that a small leak draws air in and does not let fumes out.

**2. A backdraft damper at the window.** Without one, wind or a change of air pressure can push outdoor air back through the hose and the tower into the room. Install the damper at the window end, with its arrow or its opening flap toward the outside.

The order is: printer, hose, FumeTower, hose, inline fan, backdraft damper, window.

## Two sizes

| | FumeTower | FumeTower XL |
|---|---|---|
| Body, width and depth | 172 mm | 212 mm |
| Height, active | 491 mm | 572 mm (538 mm with the 150 mm cap) |
| Height, passive | 405 mm | 474 mm |
| Room on the desk with a side inlet | 229 x 187 mm | 269 x 227 mm |
| Middle of the inlet above the desk | 163 mm | 198 mm |
| Carbon, up to the upper line | about 1.1 litres, about 500 g | about 2.2 litres, about 1 kg |
| Hose in | 100 mm | 100 mm |
| Hose out | 100 mm | 100 mm; the active tower also has a cap for 150 mm |
| Inlet, active | right or left | right, left or back |
| Inlet, passive | right, left or back | right, left or back |

At the same airflow the air stays in the carbon of the XL about twice as long, because there is twice as much of it. The smaller tower takes less room, filament and time. Everything below holds for both sizes unless a line names one.

## Two versions

**Passive** is the carbon tower alone: stand, body, inlet tube, drawer, lid and a top that narrows to the outlet tube. No fan, no electronics, no wiring.

**Active** has a head in the place of that top. The head carries a 120 mm fan under its deck, a 5 inch touch screen in its leaning front and all of the wiring, and the outlet cap stands on it. With a strong inline fan the tower's own fan adds little; with a weak one it adds more.

The inlet tube is the same part in all four towers. Bodies, drawers and lids are not: those of an active tower have the groove for the power lead, or a notch that goes round it. **Do not mix them.** An active drawer slides into a passive body without any resistance and leaves an opening past the carbon. A passive drawer in an active body stops about 4.5 mm before it is closed. The stands differ as well: only the active one has the seat for the power socket. The plate names say which tower a part is for.

## Status

Read this section before printing anything.

- The print files (3MF projects) are not in this repository. They are published on [MakerWorld](https://makerworld.com/en/models/3969940) only.
- Print files: version 1.0 of FumeTower and FumeTower XL, active and passive. Every part is a closed solid that fits a 256 mm bed, and the parts placed as assembled do not overlap (checked by script). Only the screen clips are 0.2 mm too long on purpose, so that their screws press them on the wall.
- An active XL has been printed and assembled and is in use since 2026-12-30.
- Firmware: version 0.8.1. On the 5 inch board of the first XL, the screen, touch, Wi-Fi, fan speed control, tachometer, printer connection and the update over Wi-Fi all work (2026-12-31). The report reader, fan rules, stalled-fan watch, login rules, clock and use of the MQTT library also pass their checks on a PC, and the report reader survives 300,000 damaged reports.
- Wiring: the first XL was wired from the instructions below and is in use. It has the short cable that came with the board, so its connectors sit on the opposite wall.

## How it works

1. Air from the printer enters low on one side of the body through a 100 mm hose.
2. It rises through a bed of activated carbon in a drawer, up to 45 mm deep (XL: 55 mm). The drawer pulls out to the front, so the carbon can be changed without taking the hoses off.
3. In the active tower a 120 mm fan above the bed helps the air through; in both it leaves through the tube on top, into the second hose, toward the inline fan and the window.

The inlet tube is a part of its own, held on the wall by four screws. The bodies differ in the side of the opening: right or left, both seen from the front, or back. Print the one that faces your printer. The active FumeTower has no body with the opening at the back, because the groove for the lead is there; the XL has room for both.

The carbon takes out smells and gases. It does not stop particles, so the outlet still has to go outdoors.

## What you need

Nothing here needs soldering. The passive tower needs none of the electronics. Links to buy the parts, with the options to choose, are in the [parts list (BOM.md)](BOM.md).

> **Affiliate links**: linked items in the tables below go to AliExpress. These are affiliate links. If you buy through them, the maker (madrobotnet) receives a commission.

### Electronics (active tower)

| Item | Specification | Qty | Notes |
|---|---|---:|---|
| [Display board](https://s.click.aliexpress.com/e/_c32a72Da) | Guition JC8048W550, the capacitive touch version, 5 inch, 800 x 480 | 1 | The head and the screen's frame are drawn to this board (glass 120.6 x 76 mm, by caliper). The firmware also builds for the 4.3 inch Sunton ESP32-8048S043C, which does not fit the head. |
| [Board cable](https://s.click.aliexpress.com/e/_c3xlOfsG) | 4 pins at 1.25 mm pitch (MX1.25), plug on one end only ("single head"), 30 cm long | 1 | For header P4. The cable that comes with the board was too short to reach the connectors in the first XL. The way to the farthest connector is about 27 cm in the XL and 23 cm in the smaller tower. Plugs of 1.25 mm pitch come in several shapes: compare with the one that came with the board and buy the same. |
| [USB-C angle adapter](https://s.click.aliexpress.com/e/_c3461SGC) | plug to socket, bent over its thin side; the body at most 21 x 13 x 8 mm | 1 | The converter's plug meets the board through it. With the adapter, the USB cable can be plugged in and pulled out without taking the board off, which makes maintenance easier. The XL can be built without it; the smaller tower needs it, because there is no room for a straight plug beside the board. One bent over the plug's wide side does not work: it leads the converter's plug along the board's edge into a screen clip. |
| [Fan](https://s.click.aliexpress.com/e/_c2yIr0BW) | ARCTIC P12 Pro, 120 x 120 x 25 mm, 12 V, 4-pin PWM, with its four screws | 1 | Any 12 V fan of this size with four pins fits. The default speeds are set for the P12 Pro. Some other fans keep turning at 0 %. |
| [Power adapter](https://s.click.aliexpress.com/e/_c3qvR3dW) | 12 V DC, 2 A, 5.5 x 2.1 mm plug, centre positive | 1 | 2 A, not a larger supply: the adapter's own limit is what protects the thin wires. The fan takes 0.33 A by its specification; one test lab measured 0.39 A. |
| [Fused cable](https://s.click.aliexpress.com/e/_c4mmfsQG) | 5.5 x 2.1 mm male to female, with a holder for a mini blade fuse | 1 | It goes between the adapter and the tower's socket. Do not leave the fuse out: the connectors and the converter sit in the air stream above the carbon. If you cannot get such a cable, put an inline fuse holder in the red lead (see Wiring). |
| [Fuse](https://s.click.aliexpress.com/e/_c3jjV38U) | mini blade (ATM/APM), 2 A | 1, and spares | The small fuse used in cars. The standard size (ATO/ATC) and the low-profile type do not fit the holder. If the cable comes with another rating, replace it with 2 A. |
| [DC socket with leads](https://s.click.aliexpress.com/e/_c4nauSxA) | 5.5 x 2.1 mm female socket, red and black leads about 60 cm long (XL: 70 cm) | 1 | It lies under the stand. Its seat is drawn for one measured socket: body 12 mm across and 20 mm long, with a rubber sleeve 9 mm across behind it. Sockets differ: measure yours. The lead lies in a groove and may be 5 mm thick; the groove leaves 5.5 mm for it. The length is the way from the socket to the connectors (up to 47 cm, XL 53 cm) and 10 to 15 cm to spare, so that the head can lie behind the tower while you wire it. A joint in the lead does not fit into the groove. |
| [12 V to 5 V converter](https://s.click.aliexpress.com/e/_c3GsnW3e) | 3 A, bare wire input, USB-C plug output | 1 | Powers the board. A plain converter that gives 5 V without negotiation is what is needed. Its seat fits a body of 46.4 x 27.5 x 13.8 mm. |
| [Fan extension cable](https://s.click.aliexpress.com/e/_c32ka4nO) | 4-pin PWM, about 30 cm | 1 | This cable is cut, not the fan's own. Choose one with wires in different colours if you can. |
| [Lever connectors](https://s.click.aliexpress.com/e/_c3a1TDEu) | WAGO 221-412 (2 ports) x 3, 221-413 (3 ports) x 1, 221-415 (5 ports) x 1 | 5 | For stranded wire of 0.14 to 4 mm² (24 to 12 AWG). An inline fuse holder needs one more 221-412. |
| [Foam tape](https://s.click.aliexpress.com/e/_c2wYhnxa) | double-sided, about 1 mm thick | | Holds the five connectors inside the head. |

### Other parts and tools

| Item | Specification | Qty | Notes |
|---|---|---:|---|
| [Screws](https://s.click.aliexpress.com/e/_c3TIrI2c) | M3 x 8 | 4 | Head (or passive top) to the body, through the body's sides. They cut their own thread. Heads up to 6 mm across and no washers: the front pair sits 0.8 mm from the drawer. |
| [Screws](https://s.click.aliexpress.com/e/_c3TIrI2c) | M3 x 10 | 8 (XL: 7) | Four for the outlet cap (XL: three), four for the screen. None for a passive tower. |
| [Screws](https://s.click.aliexpress.com/e/_c3TIrI2c) | M3 x 12 | 8 | Four for the inlet tube, four for the stand. In the stand an M3 x 12 ends flush with its nut, so use no washer there (M3 x 14 or 16 also fits: the nut's pocket is open above). |
| [Nuts](https://s.click.aliexpress.com/e/_c41kXSnm) | M3 hex (5.5 mm across the flats) | 12 (XL: 11) | Four for the inlet tube, four for the stand, four for the cap (XL: three). Eight for a passive tower. |
| Activated carbon | about 1.0 to 1.1 litres, about 500 g (XL: 1.6 to 2.2 litres, about 1 kg); grains of 2 mm or larger | 1 | The drawer's slots are 1.2 mm wide. 4 mm pellets and crushed carbon both work. Choose steam-activated carbon that was not treated with acid (often sold as "acid free"), above all for an active tower: acid left in the carbon can corrode the fan, the board and the connectors above it. |
| Hose and its fixing | [100 mm duct hose](https://s.click.aliexpress.com/e/_c4MyFH2C); [aluminium foil tape](https://s.click.aliexpress.com/e/_c347JJf6) (recommended) or two hose clamps | | Flexible hose, fixed at the printer and at the window, with some slack on both sides so that it does not pull on the tower. Tape around the joint seals it and puts almost no load on the printed tube. |
| [Inline duct fan](https://s.click.aliexpress.com/e/_c3tI6M2U) | 100 mm (150 mm behind the 150 mm cap), for the hose between the tower and the window | 1 | Required, for both versions. The tower's own fan does not replace it. |
| [Backdraft damper](https://s.click.aliexpress.com/e/_c42rkcQy) | 100 mm (150 mm behind the 150 mm cap), at the window | 1 | Required. Keeps outdoor air from coming back through the hose. |
| [Thin non-woven filter sheet](https://s.click.aliexpress.com/e/_c3gdkRM8) | loose and open, 2 mm thick or less, 158 x 163 mm (XL: 198 x 203 mm), traced from the lid | 1 | Keeps carbon dust out of the fan and off the screen board and the connectors, which sit in the same air. Carbon dust conducts, so an active tower should not run without the sheet; in a passive one it is optional. A cut-to-fit range hood filter or a vent register filter works. Not HEPA or mask filter material: it blocks too much air. |
| [Disc magnets, 6 x 3 mm](https://s.click.aliexpress.com/e/_c38foOCY), and instant glue (optional) | up to 6 magnets | | Three pairs hold the closed drawer. The tower works without them. The magnets of the body are glued into the inside of its back wall. Small magnets are dangerous if swallowed: keep them away from children. |
| Filament | PETG in two colours for the tower; wood-filled PLA or PETG for the stand | | The weight and the time depend on your printer and settings. Slice the project to see them before you buy filament. |
| [Anti-slip pads](https://s.click.aliexpress.com/e/_c3Lt7OjI) | self-adhesive, about 10 mm across | 4 | They go under the feet of the stand. |
| [Wire stripper](https://s.click.aliexpress.com/e/_c4NG1Epa) with a cutter, [multimeter](https://s.click.aliexpress.com/e/_c44PGaSk) | for 20 to 28 AWG | | Active tower. The multimeter is for the check before the board is connected. |
| [USB-A to USB-C data cable](https://s.click.aliexpress.com/e/_c45VUCrO), computer | | | To put the firmware on the board. |
| Screwdriver, [small zip ties](https://s.click.aliexpress.com/e/_c4sBm7L6) (up to 4.8 mm wide), tape, pen | | | Ties hold the socket, the converter and the wires. Tape and pen mark the wires before the cut. |

## Printing

The print files are on [MakerWorld](https://makerworld.com/en/models/3969940). Each tower has one main profile and one profile marked Parts:

| Tower | Main profile, one complete tower | Parts profile, print only what you need |
|---|---|---|
| FumeTower Active | 8 plates | body with the inlet on the left |
| FumeTower Passive | 6 plates | bodies with the inlet on the left and at the back |
| FumeTower XL Active | 8 plates | bodies with the inlet on the left and at the back, outlet cap for a 150 mm hose |
| FumeTower XL Passive | 6 plates | bodies with the inlet on the left and at the back |

The main profiles have the inlet on the right, seen from the front, and the active ones the cap for a 100 mm hose. A body from the Parts profile takes the place of the body in the main profile. The 150 mm cap takes the place of the 100 mm cap, if your outlet hose, inline fan and damper are 150 mm.

Open the project in Bambu Studio with "Open Project". All projects were saved for a Bambu Lab X2D with standard-flow 0.4 mm nozzles, the preset 0.20 mm High Quality with the outer wall at 120 mm/s, and the Supertack plate, with one part or one group of small parts on each named plate. If your hotend is a high-flow one, choose that nozzle type before slicing. For another printer choose yours and look at every plate again: the stand of the XL (227 mm) needs nearly the full width of a 256 mm bed and lies 14 mm from its edges, where some printers keep a corner or a strip free; on the X2D it has to be printed with the first nozzle.

| Plates of the main profile | Active | Passive |
|---|---|---|
| Body, inlet right | yes | yes |
| Head with fan and screen | yes | |
| Outlet cap for a 100 mm hose | yes | |
| Top | | yes |
| Carbon drawer | yes | yes |
| Carbon lid | yes | yes |
| Stand | yes | yes |
| Inlet tube, strip, 4 screen clips | yes | inlet tube only |
| Screen frame | yes, face down | |

- Supports: only the head needs them, under the edge of the screen's window. The project sets tree supports "on build plate only" for it, so that none grow inside the head.
- Colours: the project uses three filaments. The first (white, PETG Matte) is for the body, head, cap or top, inlet tube, strip and screen clips. The second (grey, PETG Matte) is for the drawer, the lid and the screen's frame, so that the drawer's front and the frame read as one set. The third (rosewood colour, wood-filled PLA) is for the stand. The second colourway is black: set the first filament to black and leave the other two as they are. Set each to what you have; the colours are a suggestion, the materials are not arbitrary (see the next point).
- The stand's plate is set to 4 wall loops and 20 percent infill. Keep both. Filament 3 is set to the preset for wood-filled PLA, which needs a 0.4 mm nozzle or larger. If you print the stand in PETG, change filament 3 to your PETG preset before slicing, because the two need different temperatures. Wood-filled PLA softens at about 57 °C, and the stand's plate lies right under the body's floor, over which the printer's exhaust enters. If your printer has a heated chamber or its exhaust is warm to the hand at the tower, print the stand in PETG.
- The stand prints upside down, plate on the bed. The head prints upside down as well.
- The seams are placed for you: painted on the back of the body, head, cap, passive top and legs, on the back of the drawer and on the lower edge of the screen's frame. Leave the seam position at "Aligned" and do not turn the parts on the plate. The inlet tube is the same on all four sides: fix it with its seam downward.
- The cap, the head and the passive top are set to 0.16 mm layers, because their sloping faces show the steps of 0.20 mm layers most; everything else prints at 0.20 mm. The head's support gap is 0.32 mm to match. Printing all of it at 0.20 mm or at 0.16 mm is fine too; only the time changes.
- Wall loops are set per part: 3 for the bodies and the drawer, 4 for the stand, the inlet tube, the cap and the passive top, 6 for the 150 mm cap. The hose tubes are 3 mm thick (4.5 mm on the 150 mm cap) and these loops print them solid. Keep them if you change the process preset.

| Part | FumeTower, as printed (mm) | FumeTower XL, as printed (mm) |
|---|---|---|
| body | 172 x 173 x 187 | 212 x 213 x 197 |
| head | 172 x 172 x 108 | 212 x 212 x 108 |
| cap | 171 x 137 x 104 | 211 x 177 x 140 (for a 150 mm hose: 106 tall) |
| top (passive) | 172 x 172 x 126 | 212 x 212 x 150 |
| drawer | 172 x 169 x 56 | 212 x 209 x 66 |
| lid | 158 x 163 x 7 | 198 x 203 x 7 |
| stand | 187 x 187 x 100 | 227 x 227 x 135 |
| strip | 201 x 8 x 4 | 211 x 8 x 4 |
| inlet tube | 116 x 116 x 49 | the same |
| screen frame | 140 x 91 x 10 | the same |
| screen clip (four) | 11 x 8 x 10 | 11 x 8 x 10, but 0.1 mm lower: use each tower's own |

## Assembly

There is a picture manual for each tower. The steps below describe the same assembly in words.

| | Active | Passive |
|---|---|---|
| FumeTower | [PDF, 20 pages](manual/FumeTower-Active_en.pdf) | [PDF, 11 pages](manual/FumeTower-Passive_en.pdf) |
| FumeTower XL | [PDF, 20 pages](manual/FumeTower-XL-Active_en.pdf) | [PDF, 11 pages](manual/FumeTower-XL-Passive_en.pdf) |

In the active tower the wiring is fixed in the head before the fan and the cap go in. Without the fan there is more room for your hands, and the wires are easier to tie.

1. Stand: lay an M3 nut into each of the four pockets in the body's floor, from inside, and hold each down with a strip of tape: they lie loose, and a screw from below pushes a loose nut out. Set the body on the stand, lay both on their back and drive four M3 x 12 screws from below, through the wells in the stand's plate.
2. Inlet tube: press an M3 nut into each of the four bosses inside the body, around the opening. Lay the flange on the wall and fix it with four M3 x 12 screws from outside. If a nut is loose in its pocket, a bit of tape over it holds it until the screw has caught.
3. Optional magnets: let the magnets pair up and mark the faces that touch. Put a little instant glue into each of the three holes on the inside of the body's back wall and press the magnets fully in, marked face showing. Press the other three into the holes on the inside of the drawer's back wall, marked face first. Let the glue dry before the drawer goes in. If the drawer is pushed away as you close it, turn the drawer's magnets over.
4. Passive tower: lower the top onto the body and fix it with four M3 x 8 screws through the body's sides. Go on with step 11.
5. Active tower, the screen first: lay the frame face down, lay the head over it so that the frame's block and four posts come through the head's window (the head rests on its leaning face: hold it or tape it), and lay the board on the posts, glass toward the frame. Push the angle adapter into the board's USB-C socket before that, its open end pointing away from the glass: with the board in place, the wall leaves too little room to plug it in. Put a clip on each of the board's four ears, foot toward the wall, and drive an M3 x 10 screw through clip and ear into the post until its head touches, no further: the clip presses on the board's ear. The two upper screws are reached from inside the head with a screwdriver shorter than 170 mm overall; in the smaller tower at most 128 mm long and 14 mm thick. On the small tower the board comes out again only after the fan is taken off. On the XL it comes out with the fan and the cap in place: undo the four screen screws and take the board out through the open underside of the head.
6. The wiring: do steps 1 to 3 of the next section. With the head upside down, fix the connectors and the converter and tie the wires to the eyes at the sides and the back. Keep the fan's place in the middle and the cap's screw holes in the deck clear.
7. The fan: hold it under the head's deck, blowing upward, its cable toward the right wall where the connectors are, and drive its four screws through the deck from above. In the smaller tower hold it about 5 mm toward the front as it goes up, and push it back over the last 10 mm. Plug the fan into the extension, tie up the spare cable and turn the blades by hand to check that they touch no wire.
8. The cap covers the fan's screws, so it comes after the fan. Slide an M3 nut into each of the cap's slots and put a strip of tape over each slot, lay the head on its back, hold the cap against the deck and drive the M3 x 10 screws from inside the head: two on each side of the fan (XL: one on the left, one on the right and one at the back). The right-hand hole of the XL is between the PWM and tachometer connectors: push the wires aside.
9. With the head lying behind the tower, connect the power lead (step 4 of the next section) and do the check under "First power-up". Once the head is on, you cannot reach its inside.
10. Lower the head onto the body, but do not screw it yet. Lay the lead into the groove and push what is left over down under the stand. Hold the tower from the front with one hand, because pressing on its back can tip it. Press the strip flat into the groove about 5 mm above its place, so that its hooks go in through the gaps, then slide it down until its lower end stands on the small shoulders just above the body's underside. Over the last 2 mm the hooks pull the strip inward and it gets tight. It may stop 1 to 2 mm above the shoulders. If it is loose, stick it to the lead with double-sided tape. The strip crosses the joint and lines the head up with the body. Then fix the head with four M3 x 8 screws through the body's sides. To open the tower, push the strip's lower end up by 5 mm and take the strip out, undo the screws and lift the head.
11. The carbon: take the drawer out altogether and set it on something flat. Fill it up to one of the two lines on its inside walls and level it. The lower line is 39 mm and the upper 45 mm (XL: 40 and 55 mm). Below the lower line the lid does not reach the carbon. With the filter sheet: trace the lid on the sheet, cut it out, lay it on the carbon, and fill to below the upper line by the sheet's thickness. Lay the lid on, rim up.
12. Push the drawer in until it stops, holding the body with the other hand; that contact closes the seam above the carbon, so push it home every time. The drawer goes in after the top or the head: put in first, it sits a little too deep and they come down on its edge.
13. Push the hoses onto the two tubes and fix each with aluminium foil tape wrapped around the joint, or with a clamp. Tape is the recommended way: it seals the joint and puts almost no load on the printed tube. With a clamp, tighten only until the hose no longer slips. A worm-drive clamp turned as far as it goes can crack a printed tube. The wider tube of the 150 mm cap bends more easily under a band, so use tape there.

### Handling

- The towers are tall and light, and a push at the top can tip them, more easily still with the drawer out. Stand the tower with its back near a wall and hold the outlet hose at the wall or at the desk. Pads under the four feet keep it from sliding.
- Hold the body with one hand whenever you pull or push the drawer, and carry the drawer from below as it comes out. A full drawer of the XL weighs about 1.5 kg, half of the whole tower: left hanging out, a light push on it tips the tower forward. Do not press on the handle of a full drawer that hangs out.
- Unplug the active tower before you pull the drawer out. With the drawer gone, the opening leads up to the fan, whose blades are open from below, and the fan runs at full speed whenever the board is off or restarting.
- Do not pull or lift the body by the walls on both sides of the drawer's opening. A pull there can crack the wall along a layer.
- To move the tower, take the drawer out and lift the lower body with both hands, not the neck of the cap. If a foot is caught, free it first. Do not pull: the stand hangs on the nuts in the body's floor.

## Wiring

![Wiring](hardware/images/wiring.png)

Everything electrical is in the head: the connectors and the converter under its deck beside the fan's frame, out of the main stream, and the screen board on the leaning front. Nothing seals them from the air that has passed the carbon, which is why an active tower needs the filter sheet on its carbon. Tie every wire, so that none can reach the fan. Only the DC socket is elsewhere: it lies under the stand's plate at the back, so that pushing a plug in does not push the tower over, and its lead climbs the body's back in a groove, closed by a strip, into the head.

**Never put a wire from the board into the 221-413 (+12 V). 12 V on the board's header destroys the board.** Three wires run between the header and the fan side: ground and the two signal wires. The fourth, 3.3 V, comes out of the header and must touch nothing: it gets a connector of its own.

Put the firmware on the board before you wire anything (see "Firmware"). Unplug the adapter whenever you touch a wire.

### Mark the wires first

Do not go by wire colour anywhere in this section. Colours differ between makers, and yellow is +12 V on some fan cables and the speed signal on others.

- Fan extension: look at the end the fan plugs into. It has four metal pins and a flat plastic tab behind three of them. Those three are pins 1, 2 and 3, with pin 1 at the outer end. The pin standing beside the tab is pin 4 (PWM). Follow each wire from its pin and put numbered tape on it, then cut the cable in the middle. Keep the half with the four pins.
- Board cable: plug the 4-pin cable into header P4. It fits one way. Read the four labels printed on the board beside it (GND, 3.3V, IO17, IO18). Follow each wire from its label and mark it. **Do not go by the usual colours.** On the cable from our board's box, red is GND, yellow is 3.3 V, blue is IO17 and black is IO18. Yours may differ, so go by the print. If the free ends carry pin sockets, cut them off; then strip the wires. IO17 and IO18 are the pins the firmware calls GPIO17 and GPIO18.

### Strip and join

Strip 11 mm from the socket's and the converter's leads. Any thinner wire (the board's cable, and usually the fan extension) is below what these connectors are rated for: strip 22 mm, twist it, fold the bare end double, close the lever and pull firmly. If it comes out, do it again. No bare copper may show outside a connector.

| Connector | Wires |
|---|---|
| 221-413, +12 V | socket red, converter input red, extension pin 2 |
| 221-415, GND | socket black, converter input black, extension pin 1, board P4 GND (one port stays free) |
| 221-412, tachometer | extension pin 3, board P4 IO18 |
| 221-412, PWM | extension pin 4, board P4 IO17 |
| 221-412, alone | board P4 3.3 V (one port stays empty) |

Wires join only inside a connector. Lines that cross in the picture are not connected, and the colours are for the drawing, not your wires.

The fused cable goes between the adapter and the socket; the wiring inside the tower stays the same. With an inline fuse holder you need one more 221-412: join socket red and one lead of the holder in it, and put the other lead of the holder into the 221-413.

1. Lay the DC socket in its seat under the stand's plate at the back, opening flush with the plate's edge and shoulder against the stop, and tie it down with a zip tie through the tunnel across the seat. Pushing a plug in bears on the stop; pulling one out is held by the tie alone, so pull the tie tight. If the sleeve behind the socket is thicker than 9 mm, it touches the stand's rim: press it down, or cut about 2 mm away there.
2. Pass the socket's lead through the tie eye beside the seat. Its ends are connected in step 4.
3. Turn the head over on the table with the screen side toward you. Stick the five connectors along the left wall, between the low dividers, with foam tape. In the XL they lie on the deck, levers up; in the smaller tower they stand against the wall, wire holes up. The short cable that comes with the board does not reach this far. To use it in the XL, group the connectors at the middle of the right wall, halfway up. Lay the converter in its seat and tie it down. Join the wires as in the table, but leave the socket's leads for later, and tie them to the eyes along the sides and the back. If you use an inline fuse holder, tie it and the connector before it to the eyes at the back wall, clear of the fan. Then fit the fan and the cap (Assembly, steps 7 and 8).
4. With the head lying behind the tower, put the ends of the socket's lead through the opening at the foot of the head's back wall and tie them to the eye inside. Leave 10 to 15 cm of slack. Join red and black as in the table. The lead goes into the groove later (Assembly, step 10). Leave the board's two plugs out for now and do the check below first.

### First power-up

Do this in order. It finds a swapped polarity or a miscounted pin before the board can be harmed.

1. Check the adapter's label: the symbol must show + on the centre. A centre-positive mark is not enough on its own, because the colours of the socket's leads are not guaranteed. The next steps check it.
2. Do this before the head goes onto the body. Pull both of the board's plugs (USB-C and the 4-pin cable) off the board. Plug the fan into the extension. Plug the adapter in through the fused cable, with a 2 A fuse in it. The fan must run at full speed: that is what a 4-pin fan does with no control signal. If it does not, unplug at once and check the fuse and the wiring.
3. With a multimeter on DC volts, black probe in the test slot of the GND connector, measure the others through their test slots. The +12 V connector must read about +12 V, not minus. The PWM connector must read between 3 and 5.3 V. The tachometer connector must read below 5.3 V. If either signal connector reads about 12 V, the extension's pins were counted from the wrong end: unplug and correct it.
4. Check that the converter's USB-C plug gives 5 V, with a USB-C voltage tester if you have one.
5. Unplug the adapter. Plug the 4-pin cable into the board's P4 and the converter's USB-C plug into the angle adapter, then plug the adapter in again. The screen must come on. If it stays dark, strip the converter's red and black wires again and reconnect them: in the first XL a poor grip there kept the screen dark.

Without a multimeter, steps 3 and 4 cannot be done, and a miscounted pin or a fan that pulls a signal wire above 5 V can damage the board's pin. Borrow one rather than skip them.

With the board off, restarting or being flashed, the fan runs at full speed. That is normal.

If the fan stays at full speed while the screen is on, the PWM wire has no contact. Unplug the adapter and refit the two wires in the PWM connector: IO17 of the board's P4 and wire 4 of the extension.

### About the PWM wire

The board drives the PWM wire directly at 3.3 V. While the board is powered, this is within the limits of the board's chip whichever way the fan is built: the standard allows the fan to pull the wire up to at most 5.25 V with at most 5 mA, and the pin holds it at 3.3 V. ARCTIC repeats those limits for the P12 Pro and does not say what voltage the fan reads as "high"; the standard defines only the low level (0.8 V). The P12 Pro in the first XL follows the 3.3 V signal. If another fan does not follow the speed, see the firmware README.

## Firmware

The firmware is installed from the browser. Its source is a PlatformIO project in `firmware/`.

1. Put the firmware on the board first, before it goes into the head and with nothing plugged into P4: connect it to the computer with a USB-A to USB-C cable (one that carries data, not a charge-only cable), open the [**installer page**](https://madrobotnet.github.io/fumetower/) in Chrome or Edge and press the button. The board's serial chip is a CH340, which some computers need a driver for. To build it from source instead, run `pio run -e jc8048w550 -t upload` in `firmware/`.
2. Unplug it from the computer, mount it (Assembly, step 5) and do "Wiring" above. Later versions come over Wi-Fi ("Updating the firmware" below). The converter's plug uses the same USB-C port, so flashing over USB again means lifting the head: unplug the adapter, take the strip out and the four side screws off, and lay the head on its back beside the tower as far as the lead allows (or open the two lever connectors that hold the socket's leads).
3. The screen shows "First setup", in English. The button `한국어` at the top right switches to Korean. The choice is kept.
4. Your Wi-Fi can be joined on the screen itself: press `Join Wi-Fi on this screen`, pick the network and type its password. It is saved once the tower has joined; step 5 is then not needed. A network that hides its name is not listed; use the phone for that one.
   With a phone: join the Wi-Fi network `FumeTower-Setup`. Its password is the twelve characters on the screen (`xxxx-xxxx-xxxx`, hyphens included) and is new at every power-up. Then open `http://192.168.4.1`.
5. Enter your Wi-Fi. After the restart, open the address shown on the tower's screen (Setup, then the Printer tile), or `http://fumetower.local`.
6. The page now asks for a password. It is the eight characters on that same tile. Once in, you can change it to one of your own.
7. Add the printer. On the tower's screen: Setup, the Printer tile, `Find a printer`, pick yours and type the access code (on the printer's screen, under LAN settings). It is saved once the printer has accepted the code. On the web page: "Look for printers", pick yours, enter the access code and save. A printer that is not found can only be entered on the web page.

### Updating the firmware

From firmware 0.8.0 on, the tower updates itself over Wi-Fi.

- Once a day it looks at the latest release of this repository. When there is a newer version, its screen asks "There is new firmware. Update now?". `Update` downloads and installs it, then the tower restarts. `Later` asks again after a week.
- Nothing is installed without that tap, and nothing is asked during a print.
- Settings and the carbon's hours are kept.
- Leave the power on for two minutes after the restart. In that time the new version checks itself; if it does not start properly or the power is cut, the tower goes back to the version before.
- On the web page, under Settings, Firmware: `Look now`, a switch for the daily look, and a field to send a firmware file yourself (the release file that ends in `-update.bin`, or `firmware.bin` from your own build). A file also needs a tap on the tower's screen.

### Keeping it safe

- Do not open this device to the internet (no port forwarding on the router). It is made for the network at home only.
- Before you sell it or throw it away, do a factory reset on the web page and have the printer make a new access code. The reset wipes the whole settings area and the record that a crash leaves in the flash.
- Leave the certificate check on.
- If the tower's screen asks about firmware from the settings page and you did not send any, tap `Cancel` and change the page's password.
- Type the Wi-Fi password and the access code on the tower's screen where you can. What is typed into the web page can be read by someone listening on the same network.
- Check a downloaded firmware file against `SHA256SUMS.txt` before you flash or send it (`sha256sum -c SHA256SUMS.txt`; on Windows `certutil -hashfile FILE SHA256`).
- Whoever holds the device can read the saved Wi-Fi password and access code over USB. Flash encryption is not used: it cannot be undone and would stop you from flashing over USB.

### What it does

- While a print runs, the fan turns at a base speed (30 %). When the printer runs its own exhaust fan, the tower follows it up to a ceiling (50 %).
- With no print running the fan stands still. If the printer's exhaust fan is switched on by hand, the tower follows it in the same way and stops when it stops.
- After a print it keeps going for 10 minutes, then stops. If the printer drops off the network during a print (Wi-Fi lost, or the printer switched off), the print is taken to go on unseen: the fan holds its speed for as long as the printer last said the print would still take, at least 10 minutes, then runs the 10 minutes that follow any print and stops. When the printer is seen again, what it reports counts.
- The screen and the web page can set a manual speed.
- If a part of the program stands still for a minute (the printer connection: three minutes), the board restarts by itself and picks the print up again. The web page's status data (`/api/status`) says what the last restart was for.
- What you choose stays until you change it, through a power cut as well: language, manual mode, brightness, the resting screen, the clock's place, the carbon limit.
- It counts fan run time and says when the carbon is due. The limit starts at 200 hours, meant for about 1 kg of carbon; with the 500 g of the smaller tower set it to 100 hours. How long carbon lasts depends on the filament, the humidity and how much carbon there is. When the air from the outlet starts to smell, set the limit to the run time at that moment. The web page does it with one button, or with a tick when you mark the carbon as replaced. The page takes 10 to 500 hours; the screen steps by 50.
- After five minutes without a touch the screen rests: the icon, the print's progress and the time it will be done, or a clock when nothing prints, and the hours of carbon left. The drawer in the icon is as full as there is carbon left, and air rises from it while the fan turns. Under Setup, Resting screen, it can go dark at night (11 PM to 7 AM) or always.
- The board has no clock of its own that runs without power. It gets the time each time it starts, a few seconds after Wi-Fi is up. Until then, or with no place chosen, no clock is shown and nothing is dark at night.
- The web page has a home view (fan speed, manual speed, print progress, carbon) and a settings view. On a wide screen it uses two columns.

![The web page on a phone](firmware/docs/web_en.png)
- It warns when the fan is driven but does not turn: the fan tile on the home screen turns amber and the web page shows a warning. The warning appears after the fan has been driven at 10 % or more for 5 seconds with no tachometer pulse for 3 seconds, and goes away when the fan turns again. It can be switched off on the web page.

The three numbers can be changed on the web page. With the P12 Pro, 50 % is about 24 dB(A) at one metre in Cybenetics' test.

The printer is reached only over the local network, through its own MQTT broker. No cloud account and no Home Assistant are involved. The tower asks two things from the internet. One is the time, from a public time server (NTP), only while a place is set under Setup, Clock. With Korean as the language, Seoul is taken until another place is chosen; "No clock" stops the asking. The other is the list of the latest firmware on GitHub, once a day; the switch is on the web page under Firmware. Before the access code is sent, the firmware checks that the device answering holds a Bambu Lab certificate issued to the printer's serial number.

More detail, in Korean: [firmware/README.ko.md](firmware/README.ko.md).

## Limits

- Use it with an inline fan between the tower and the window. The tower's fan adds little flow once such a fan is pulling, and without one the tower moves much less air through the carbon.
- With the inline fan off, the space above the tower's fan is above room pressure, and filtered air leaks a little at the cap's foot. The opening for the lead at the foot of the head lies below the fan, where the fan draws: a little room air comes in there.
- Do not lift the tower by the cap. Dry the filament before you print the cap, the head and the body.
- The tachometer is read on GPIO18. On our 5 inch board this works together with touch and reads about 3,000 rpm with the fan at 100 %. The vendor's schematic, however, also joins GPIO18 to the touch chip through a link (R17). On a board where that link is closed, the speed may not be read or touch may misbehave. In that case move it to GPIO11, 12 or 13 (pins 2 to 4 of header P2) on the web page. The card slot must be empty, and P2 pin 1 must not be used: the print beside it says IO18, but the schematic says it is the touch data line.
- The settings page asks for a password, but it is served over plain HTTP. Someone who can listen in on your network can read the password as it is typed. Do not use a password you use elsewhere. The firmware README lists what is and is not protected.
- The web page shows which field the X2D's exhaust fan value was read from. If a printer update changes that field, the tower may stop following the exhaust fan.

## Layout

- `BOM.md` the parts list with links to buy.
- `manual/` picture assembly manuals (PDF, all four towers, English and Korean).
- `hardware/` pictures of the parts and assembly. The print files and the scripts that generate the parts are not in this repository; the print files are published on [MakerWorld](https://makerworld.com/en/models/3969940).
- `installer/` the page that puts the firmware on the board from the browser. A new release updates it by itself.
- `firmware/` the PlatformIO project, PC tests (`sh test/run.sh`) and a PC preview of the screens (`sh sim/build.sh`).

## Licence

- The firmware and everything else in this repository are under the GNU General Public License, version 3 (`LICENSE`), copyright 2026 madrobotnet. You may use, change and pass them on, also for money, as long as you pass on your source under the same licence.
- The print files are not part of this repository. They are published on [MakerWorld](https://makerworld.com/en/models/3969940) under the licence stated there.
- Libraries, fonts and certificates used by the firmware are listed in `firmware/THIRD_PARTY.md`.
- The way the printer is reached and the list of Bambu Lab certificate authorities follow [Bambu Bar](https://github.com/rolottr/bambu-bar) (MIT).

Bambu Lab and X2D are names of Bambu Lab's products. This project is not affiliated with Bambu Lab.
