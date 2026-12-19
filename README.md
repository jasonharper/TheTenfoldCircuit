# The Tenfold Circuit
## ~~It's like The Eightfold Path, but it goes up to 10.  That's two folder.~~
## A real-time, 10-lead continuity visualizer
![Testing a DP3T rotary switch that doesn't behave quite like you'd expect](assets/Tenfold%20rotary.gif)

Ever stared at an unmarked, sealed multi-position rotary switch or a mystery wire harness, dreading the tedious game of multimeter continuity-probe roulette?
The Tenfold Circuit solves that. Clip up to 10 test leads onto your mystery component, and the screen draws a live schematic of how the pins are connected—including diode symbols if current only flows one way. Flip a switch, and watch the connections update in real time.

![A SPDT alternate action pushbutton with LED illumination](assets/Tenfold%20illum%20push.gif)

The terminals can be freely dragged around the screen, perhaps to match the physical layout of the device being tested.  If more than two terminals are connected together, a minimal spanning tree algorithm is used to simplify the display - for example, shorting all ten leads together produces 9 short lines, rather than a complete mesh (mess?) of 45 lines.  Tapping on a diode symbol applies limited current to those two terminals, illuminating it if it's actually a LED.

Note that networks of diodes may not be displayed properly.  For example, a loop of diodes all facing the same direction will be detected as wires, since current *can* flow both ways - it's just not taking the same path in each direction.  Series diodes with a total forward voltage over 5V won't be detected at all.

## WARNING: Not cost-effective
Everything that this device does could be done with a multimeter - it just does it faster, and with more style.  It's an idea that I've had in the back of my mind for many years, the only reason I actually built it now is that I realized I had the main components laying around gathering dust:

* A Gameduino 3 display, from the original Kickstarter, that I'd never found the right project for.
* An Arduino Mega, salvaged from an obsolete 3D printer.

The only thing I specifically bought for this project was a set of ten color-coded test leads - and even that cost twice as much as a basic multimeter, so caveat fabricator.

## WARNING: AI generated content
The Arduino code, and the OpenSCAD code to generate the 3D-printable enclosure, was entirely written by Google Search AI Mode.  All I did was tweak some parameters - because that's all I needed to do:  the AI wrote more functional code than I would have bothered with.  In particular, the minimal spanning tree algorithm for display simplification was entirely the AI's idea.

## So you want to build one anyway
![Inside of 3D printed enclosure - Gameduino, Arduino, 10 resistors, 10 binding posts](assets/Tenfold%20inside.JPG)

I didn't bother drawing a schematic, because there's nothing to this project - a Gameduino display, stacked on an Arduino, with ten test leads connected to arbitrary GPIO pins (avoiding the few used by the display), with series resistors for protection.  (150-500Ω will work.  The pins you used are specified in an array at the top of the sketch.)

Note that a Mega isn't really a good fit for this project - its long axis doesn't align with the display's - but does have the advantage of having pins that are still accessible with the display plugged in.  You want a board that runs at 5V - at 3.3V it wouldn't be able to detect or illuminate blue or white LEDs.  Also note that the Mega, and some other Arduino boards that otherwise accept standard shields, have an incompatibility with the Gameduino: they don't have the hardware SPI pins in the same place.  You can either install jumper wires (that's what I did), or you can configure the Gameduino library to use software (bit-banged) SPI.  Details are on the Gameduino site.

You're not likely to find a Gameduino 3 these days, unless you have one left over from the Kickstarter like I did.  You can get a Gameduino 3X, or various other display boards based on the EVE FT81x/BT81x GPU chip, but you'd need to modify the code for their actual resolution.

There's nothing special about having 10 test leads.  My original design target was 8 - but once I saw that set of ten leads on Amazon, using the standard resistor color code, that became my obvious choice.  The Mega has enough pins to do 50 leads, although you'd certainly want a larger screen for that, and I suspect the display updates would get pokey.  Also, you'd need to worry about the Gameduino's limited display list size - going much beyond 10 leads would require that the display be simplified somehow.  (Perhaps you could drop the gradient-filled lines, and have each connection shown as a solid color that's the midpoint between the colors of the two terminals being connected.). There is a hidden stress-test feature in the code: connect a certain pin (currently 23) to ground, and the display shows an absolute worst case scenario (diodes between every pair of pins).  The device will hang with an error message if the display list overflows.
