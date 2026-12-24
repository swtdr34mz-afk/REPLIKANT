# Changes

## Unreleased

## 1.5
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.4
- Cleaner long delays: high notes no longer fold back as a metallic hash at long times
- OSC really sings now: hold it and the lines build up to a full self-oscillation within a few seconds
- FEEDBACK all the way up tips over into runaway like the original; the rest of the knob is unchanged

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.1
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.0.1
- Louder, clearer repeats: the compander now tracks exactly, so the echoes come back as loud as you played (up to +6 dB on loud material), and long times stay brighter

## 1.0.0
- First release: REPLIKANT, a stereo analog delay pedal in the spirit of the Walrus Audio Meraki - projected as a hologram
- Two bucket-brigade lines, left and right: the longer the time, the darker and grainier the repeats
- Analog all the way: a warm input stage, tape saturation with wow, flutter and head bump on every repeat
- PARALLEL, PING-PONG and SERIES, a quarter, a dotted eighth or an eighth per line, tap tempo or the host's tempo
- SMOG smears the repeats into a cloud, LIFESPAN lets every repeat age, RAIN breaks them into drops across the stereo field, DUCK makes room while you play
- FREEZE holds the loop forever; hold TAP / OSC and the lines sing
- Built as a send effect for D4WN: MIX all the way up gives only the repeats

