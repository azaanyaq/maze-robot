# Design Decisions

## Overall
| Decision | Why |
|---|---|
| Stop *before* every card, never use the walls | Stays as close to the brief as possible |
| All tuning values in `config.h` | One place to change anything while testing |
| One file per job, layered (`mode` → `nav` → `motor` / `color` → drivers) | Easier to read, test and debug each part on its own |

## Modes and calibration
| Decision | Why |
|---|---|
| Button-selected modes (RF2 + RF3 hold × 1–4) | Changing a value used to mean reprogramming, which made testing slow |
| Live turn calibrator with a 180° test | Tune turns quickly at a new venue, no laptop needed. A 180 shows errors 4× bigger |
| Colour calibrator mode | Card readings depend on the room's lighting |
| Calibrations saved to EEPROM | Kept after reset or power-off, made testing/calibrating much easier        |
| EEPROM marker cleared first, written last, plus a checksum | A half-finished or damaged save is ignored and the `config.h` defaults are used instead |
| `ee_` instead of `eeprom_` | XC8 already has `eeprom_` macros that clash |

## Motors
| Decision | Why |
|---|---|
| 1% ramps on every start and stop | Sudden starts made the wheels slip and twisted the heading |
| Slower ramp for straight drives | Less wheel slip over long distances |
| Turns built from 45° steps with a pause between | Each step starts from still, so turns repeat reliably |
| Settle pause after every move | Buggy is fully still before the next move or reading |
| Low drive and turn power | Stops before the wall, and turns are easier to control |
| Separate left and right turn times | The two motors aren't matched |
| Drive trims (straight drives only) | One motor is stronger, so the buggy drifted |
| 10-bit PWM instead of 8-bit | A 1–2% trim actually changes the wheel speed |
| Brake mode | Sharper response from the motors |
| Battery compensation, read only while stopped | Same movement at any charge. A reading under load would sag |

## Navigation
| Decision | Why |
|---|---|
| Two-stage approach: drive, then creep | Fast in open space, precise near the card |
| Double-check every stop | Avoids stopping on noise or a dark patch of the room |
| Creep to the lowest card stop first, then to the guessed colour's stop | Safe distance whatever the card is, and the second guess is more reliable from closer |
| Back off half a square after each card | Room for any turn, including the 180 home |
| Return home by replaying the move log in reverse, turns mirrored | No need to read cards on the way back |
| Drives logged in Timer0 ticks, split at ~61 s | Accurate replay without the 16-bit timer overflowing |
| Black or unknown → turn right 90 like red | Keeps exploring instead of getting stuck |

## Colour sensing
| Decision | Why |
|---|---|
| LED on minus LED off | Removes room light |
| Baseline with nothing in front | Removes LED light leaking straight into the sensor |
| Fingerprint as ratios (÷ C) | Stays the same at any distance |
| Extra red / green / blue-only LED readings | Separates colours that look alike under white light |
| Nearest-match over 6 numbers | Simple, and works with calibrated references |
| 3 matching reads in a row, max 8 | One bad read can't decide the card |
| Three black checks (too dark, shadow, close but dim) | Black reflects almost nothing, and its sheen can look pink |
| Black threshold set halfway between black and the darkest card | Worked out from the venue's own calibration |