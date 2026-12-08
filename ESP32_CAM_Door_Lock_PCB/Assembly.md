# ESP32-CAM door-lock carrier · Revision A

98 × 65 mm, two copper layers. The editable file is a standalone KiCad 10 PCB. The fabrication ZIP contains the board outline, copper, mask, silkscreen and two Excellon drill files. Use 1.6 mm FR-4 and at least 1 oz outer copper as the prototype build specification. Fit through-hole components on the silkscreen side.

## Populate

| References | Quantity | Part |
|---|---:|---|
| J1, J2 | 2 | 1 × 8 female sockets, 2.54 mm pitch. Row centers are 22.86 mm apart. |
| R1, R2 | 2 | 330 Ω axial resistors, DIN0207, 7.62 mm lead spacing |
| D1, D2 | 2 | 3 mm LEDs, red and green respectively. Square pad 1 is cathode. |
| SW1 | 1 | Normally open 6 × 6 mm through-hole tactile switch, 6.5 × 4.5 mm pin rectangle |
| J3, J6, J7 | 3 | Two-position screw terminals, Phoenix MKDS-1,5 pattern, 5.08 mm pitch |
| J4, J5 | 1 each | Four- and three-position terminals from the same family |
| H1–H4 | 4 | 3.2 mm non-plated mounting holes. Use insulating spacers. |

Fit the AI Thinker ESP32-CAM camera-side up, with its antenna extending beyond the marked edge. Align the module's 5V pin with the J2 end marked 5V and its 3V3 pin with the opposite J1 end marked 3V3. The 3V3 pad is an orientation marker and is intentionally unpowered. Keep the microSD slot empty. Before ordering, print Top_Layout.pdf at actual size and compare your module, connectors, switch and enclosure to it.

## Wire the external parts

Pins below are listed left to right when viewing the component side with the terminals along the bottom.

| Connector | Pins 1 onward | External connection |
|---|---|---|
| J3 | +12 V, GND | Regulated DC supply sized for solenoid current plus electronics |
| J4 | IN+, IN−, OUT+, OUT− | Connect each terminal to the corresponding terminal on an external non-isolated 12 V-to-5 V buck. Both negatives are common on the PCB. |
| J5 | +5 V, GND, IN | Relay module power and logic. Use a module with an active-HIGH, 3.3 V-compatible input that does not pull GPIO2 up to 5 V. |
| J6 | COM, NO | Two wires to the relay's dry contacts. Leave relay NC unused. |
| J7 | Lock +, lock − | 12 V DC power-to-unlock solenoid. Fit a flyback diode at the coil, striped cathode to lock +. Select it for the actual coil current and reverse voltage. |

D1 and D2 are indicator LEDs. The separate diode across the solenoid wires is an external part. The 12 V high side runs J3 → J6 COM → external contact → J6 NO → J7 +. The buck's 5 V output feeds the camera and relay. Short-circuit protection, reverse-polarity protection, and a USB programmer are external. Use a current-limited supply on the bench.

## Bring-up

1. Before connecting modules, check connector orientation and check for shorts between +12 V, +5 V and GND.
2. Connect the buck and power supply with the camera, relay and lock disconnected. Adjust the buck, then measure 5 V at J2 pad 8 relative to J2 pad 7.
3. Disconnect power, fit the camera and connect relay control. With the lock disconnected, verify boot, enrollment and the five-second relay pulse. Check the relay also stays idle during reset.
4. Confirm the relay's DC inductive-load rating, supply, diode, connector and board current capacity against the measured lock current and duty cycle before connecting the lock. No load-current or temperature-rise test has been performed.

GPIO2 drives relay IN, GPIO13 drives the red LED, GPIO12 drives the green LED, and GPIO14 connects the enrollment switch to GND. The firmware enables its internal pull-up. Use a separate programmer or program the module before insertion.

## Verification

The DRC report covers PCB geometry and routed connectivity. This revision has no schematic-based ERC sign-off, enclosure fit test or physical prototype result. The circuit reference PDF illustrates the system wiring. Component designators in the PCB BOM govern assembly.

Module mechanical drawing: https://media.digikey.com/pdf/Data%20Sheets/DFRobot%20PDFs/DFR0602_Web.pdf (page 2).
