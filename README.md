# PUCK ORBIT (Sega Master System)

An original first-person air-hockey game set on a space station. You play three
robot opponents in a row: DOZER, VEGA and MAGNAX. The first to score 7 wins each match.

## Controls
- D-pad: move your mallet (up pushes it forward)
- Button 2: dash (move faster)
- Button 1: menu select / start
- PAUSE: pause the game

## 3-D glasses
On the title screen, select "3-D GLASSES" and press left or right:
- OFF: normal display
- ON: SegaScope-compatible shutter glasses. Left and right eye images alternate every frame.
- SWAP: the same, with the eyes swapped, in case the depth looks inside out on your setup

Without glasses, 3-D mode looks doubled and flickery. That's expected.

## Building
You need SDCC 4.2+ and devkitSMS in ~/.devkitsms. Run `make`.
tools/gen.py draws all of the graphics procedurally. `make playtest` runs the headless tests.
