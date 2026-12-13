# Course project - Mine navigation search and rescue



# Group 14 - "The C(eos)"

An autonomous buggy that reads coloured cards with the Colour Click, does what each card says, and returns to where it started when it finds the white card. It is written in C for the PIC18F67K40.

**Design philosophy: stay as close to the brief as possible.** The buggy must stop BEFORE every card, and it should try not to use the walls to find its way. Every straight line and every turn comes from the buggy's own calibration. This design philosophy elevated the projects complexity and challenged us to use innovative methods to tackle the bumpy floors and uneven wheel powers.


## Quick start - For those who want to plug and play

### 1. Program the buggy
1. Open the project in MPLAB X and build it with XC8.
2. Go to **Project Properties → PICkit 4 → Memories to Program** and tick **Preserve EEPROM Memory**. This is an extremely important step as if you skip this, programming wipes the saved calibrations.
3. Program the board.

### 2. Pick a mode
Hold RF2 + RF3 together for 1 s, then let go. Do this 1 to 4 times in a row. The RD7 LED flashes the same number of times as the mode number once it's picked.

| Mode | Hold RF2+RF3 | What it does |
|---|---|---|
| 1 – Turn calibrate | ×1 | Tune the left and right turns |
| 2 – Colour raw | ×2 | Streams live sensor readings to the PC (press reset to leave) |
| 3 – Navigate | ×3 | **Default at power on.** Runs the maze |
| 4 – Colour calibrate | ×4 | Teaches the buggy every card, then switches to mode 3 |

### 3. Calibrate

**Colours (mode 4)**
1. Point the buggy at open space and tap RF3. This measures the baseline.
2. For each card, hold it in front of the sensor:
   - tap **RF3** to start measuring (RD7 turns on)
   - hold **RF3** until RD7 turns off to stop
   - Note! We measured at a distance of 5cm, the distance at which you measure depends on where you would like the buggy to stop
3. The cards go in this order: red, green, blue, yellow, pink, orange, light blue, white, black. Holding RF3 while it's waiting for the next card redoes the previous one, so a bad reading can be fixed without starting again. All 9 must be measured before anything is saved.
4. At the end the buggy then goes straight into nav mode.

**Turns (mode 1)**

| Button | Action |
|---|---|
| RF2 tap | Test a 180° turn |
| RF3 tap | Turn longer (1 blip) |
| RF3 hold | Turn shorter (2 blips) |
| RF2 hold | Swap side (1 flash = right, 2 flashes = left) |

Every change is saved as soon as you make it.

### 4. Run
1. Put the buggy at the start, facing an open area.
2. Tap RF2.
3. It drives card to card, then comes home when it reads white.

### Useful tips
- **Serial output:** USB at 19200 baud (RealTerm). At power on it prints whether the colour and turn calibrations were loaded from EEPROM or from the `config.h` defaults.
- RH3 LED on means the battery is low, so charge it.
- **Tuning values** are all in `config.h`.

## Colour code

| Colour | Instruction | Notes |
|---|---|---|
| Red | Turn right 90 | |
| Green | Turn left 90 | |
| Blue | Turn 180 | |
| Yellow | Reverse 1 square, turn right 90 | |
| Pink | Reverse 1 square, turn left 90 | |
| Orange | Turn right 135 | |
| Light blue | Turn left 135 | |
| White | Finish, return home | |
| Black (wall) | Turn right 90, keep exploring | Unreadable cards are treated the same way |

## Testing and iteration

Our first versions read colours well on the bench, but kept going wrong once they were moving in the maze. Most of the work went into making the buggy's movement repeatable and reliable without touching any wall.

**Jitter that changed the buggy's heading.** Sudden starts and stops made the wheels slip, and each jerk twisted the buggy slightly. After a few cards it was pointing in the wrong direction. We fixed it in 4 ways:
- **Gradual power ramps** on every start and stop, with a separate, slower ramp for straight drives and creep steps.
- **45° turn steps**, so a 90° turn is 2 steps and a 180° turn is 4. Each step pauses until the buggy is completely still.
- **A settle pause** after every move.
- **Lower turn power**, so the stopping point is easier to control.

**One motor seems stronger than the other.** The buggy drifted to one side on straight drives. We fixed it in 3 ways:
- **Drive trims:** each wheel gets its own percentage of power when driving straight.
- **Separate left and right turn times**, each calibrated on its own, because the two motors turn differently.
- **10-bit PWM** instead of 8-bit, so a trim of 1–2% actually changes the wheel speed.
- **Battery compensation:** motor power is scaled up as the battery voltage drops, so it moves the same at any charge level.

**Why we built the modes.** At first, changing a turn time meant editing the code and reprogramming the buggy, and every value was lost each time. That made testing very slow. So we added:
- button-selected modes
- a live turn calibrator with a 180° test button
- a raw colour view for checking sensor readings
- a colour calibrator that saves to EEPROM

Calibrating at a new venue now takes minutes and needs no laptop.

> **Video – testing and iteration**
> 
> [![Testing and iteration](https://img.youtube.com/vi/saKlGFBDOzI/hqdefault.jpg)](https://youtube.com/shorts/saKlGFBDOzI)


## Testing day

We ran three mazes of increasing difficulty.

- **Easy:** completed perfectly with no help.
- **Medium and hard:** completed with minimal assistance.

> **Video – easy maze**
>
> [![Easy maze](https://img.youtube.com/vi/d97dw4cO_P4/hqdefault.jpg)](https://youtube.com/shorts/d97dw4cO_P4)

> **Video – medium maze**
>
> [![Medium maze](https://img.youtube.com/vi/CmBpI1sJg90/hqdefault.jpg)](https://youtu.be/CmBpI1sJg90)

> **Video – hard maze**
>
> [![Hard maze](https://img.youtube.com/vi/6xuZ3ex04AE/hqdefault.jpg)](https://youtu.be/6xuZ3ex04AE)

## Deep dive

### File map

| File | Job |
|---|---|
| `main.c` | Sets up all the hardware, then hands over to `mode_run()` |
| `config.h` | **Every tuning value in one place** |
| `mode.c` | Picks the mode from button presses; turn-cal buttons and raw colour output |
| `nav.c` | Maze logic: approach, creep, reading the card, the instruction, the move log, returning home |
| `motor.c` | 10-bit PWM, ramps, trims, battery compensation, timed turns and reverses |
| `color.c` | Colour Click: sensor setup, LED control, removing room light, reflection, fingerprints |
| `colorcal.c` | Colour calibration mode, plus saving and loading the colour references |
| `turncal.c` | Turn calibration: changes a turn time by one step, then saves, loads and prints the turn times |
| `eeprom.c` | `ee_read` / `ee_write`. Named `ee_` because XC8 already has `eeprom_` macros |
| `buttons.c` | RF2/RF3 tap and hold detection; RD7 flashes and blips |
| `battery.c` | ADC reading of BAT-VSENSE (averaged over 16 samples) and the low-battery LED |
| `timer.c` | Timer0 stopwatch: 1 tick = 1.024 ms |
| `serial.c` | EUSART4 text output to the PC at 19200 baud |
| `i2c.c` | MSSP2 I2C master (from the lab) |

### How the files connect

Each file only calls files in the layers below it. `mode.c` picks which layer 3 file runs, depending on the mode, and `config.h` sits under everything with all the tuning values.

<img width="765" height="732" alt="Flow Chart" src="https://github.com/user-attachments/assets/1c012542-6269-4523-b87c-384ba5dc3301" />


### Pins

| Function | Pins |
|---|---|
| Left motor | RE2 (CCP1), RE4 (CCP2) |
| Right motor | RC7 (CCP3), RG6 (CCP4) |
| Colour sensor (I2C) | RD5 SDA, RD6 SCL |
| Colour Click LED | RG1 red, RA4 green, RF7 blue |
| Buttons | RF2, RF3 |
| Status LED | RD7 |
| Battery sense | RF6 |
| Low-battery LED | RH3 |
| Serial | RC0 TX, RC1 RX |

### Program flow

```
power on → init hardware → load colour + turn calibration from EEPROM
        → wait for buttons → mode 3, RF2 tap → nav_run():

  measure baseline (open space)
  repeat:
     drive_to_card()   approach → creep to 5 cm
     read_card()       same colour 3 times in a row
     back_off()        wheels to the middle of the square
     white?            → break
     do_instruction()  turn / reverse, logged
  return_home()        turn 180, replay the log backwards
```

### Motors
- **PWM:** Timer2 at 10 kHz drives CCP1–4 with 10-bit duty. Brake mode is used, so the motors respond sharply.
- **Final power** = the requested power × battery correction × wheel trim.
  - Battery correction = `BATTERY_REF / battery now`, so it goes above 100% as the battery drains.
  - Trims are only used when driving straight. Spins use the separately calibrated turn times instead.
- **Every move ramps up and down 1% at a time.** There are three ramp speeds:
  - turns and back-off
  - long drives
  - creep steps
- **Turns are made of 45° steps.** Each step is: spin for `turn_left_45_ms` or `turn_right_45_ms`, ramp down, then pause `TURN_STEP_PAUSE_MS`.

### Colour sensing
- **Room light removed:** every reading is taken twice, once with the LED **on** and once with it **off**, and the two are subtracted. Only the buggy's own light is left.
- **Baseline removed:** at the start, the LED light that leaks straight into the sensor is measured with nothing in front. That amount is subtracted from every later reading.
- **Fingerprint:** the card is lit with the white LED, then with the red, green and blue LEDs one at a time. That gives 6 numbers, each divided by the total (clear) reading:
  - r, g and b under white light
  - the brightness under the red, green and blue LEDs on their own

  Because each one is a ratio, the fingerprint stays almost the same at any distance.
- **Matching:** the buggy picks the reference card with the smallest total difference across the 6 numbers. A colour only counts once it comes up **3 times in a row**. If it doesn't within 8 reads, the card is *unknown* and treated like black.

### Approach and creep
1. **Approach:** the buggy drives at normal speed and checks two things roughly every 0.25 s:
   - the **reflection**, meaning LED light bouncing back
   - the **room light**, looking for a shadow
2. **Double-check:** after a reflection stop, it measures again standing still. After a shadow stop, it takes a few test steps forward. If nothing is really there, it carries on driving.
3. **Creep in two stages** so every card is read from about the same distance it was calibrated at:
   - First it guesses the colour from where it stopped, and creeps to the lowest 5 cm reflection of any card. That distance is safe whatever the card turns out to be.
   - Then it guesses again from closer up, and creeps to that colour's own 5 cm reflection.
4. **Safety stops while creeping:**
   - one step makes the reflection jump a lot (it's very close)
   - several steps in a row with no rise (it's touching)
   - it reaches the maximum number of creep steps

### Black detection
1. **Too dark:** the card reading is below `black_threshold`, which calibration sets halfway between black and the darkest card.
2. **Shadow stop:** the room light dropped even though no light was reflected.
3. **Close but dim:** the reflection keeps rising fast, which means it's close, but stays dimmer than any card would be at 5 cm. This catches the sheen that makes black look pink.

### Returning home and exceptions
- **Move log:** every move on the way in is saved as a type and an amount:
  - **forward drives** store their time in Timer0 ticks; the creep steps and back-off are folded into the same entry
  - **turns** store their angle
- **Going home:** at white, the buggy turns 180° and replays the log **newest first, with left and right swapped**. Forward drives are replayed for the same number of ticks. Reverses stay as reverses, because of the 180° turn at the start.
- **Exceptions:**
  - Black walls and unreadable cards are handled like red (turn right 90), so the buggy keeps exploring.
  - If the log (`MAX_MOVES` = 60) is nearly full, it gives up and goes home.
  - Drives longer than ~61 s are logged in pieces, so the timer never overflows.

### EEPROM layout

| Addresses | Contents |
|---|---|
| 0 | Colour "valid" marker (`0xC6`) |
| 1 – ~70 | 8 card fingerprints and stop values, black threshold, black stop, checksum |
| 200 | Turn "valid" marker (`0x5A`) |
| 201 – 205 | Left and right 45° times (2 bytes each), checksum |

The marker is cleared before saving and written **last**. If the power cuts out partway through a save, the data is ignored instead of being loaded half-wrong. If the marker or checksum is wrong, the defaults in `config.h` are used.

### Key tuning values - in config.h

| Value | What it changes |
|---|---|
| `DRIVE_POWER`, `TURN_POWER` | Speed when driving and turning |
| `LEFT_DRIVE_TRIM`, `RIGHT_DRIVE_TRIM` | Driving straight |
| `RAMP_DELAY_MS`, `DRIVE_RAMP_DELAY_MS`, `CREEP_RAMP_DELAY_MS` | How gently it starts and stops |
| `TURN_STEP_PAUSE_MS`, `SETTLE_MS` | Pauses for repeatable turns |
| `REVERSE_SQUARE_MS`, `BACKOFF_CM` | Reversing distances |
| `WALL_SIGNAL`, `AMBIENT_DROP` | How sensitive the approach is |
| `CREEP_MS`, `CREEP_TOO_CLOSE`, `CREEP_NO_RISE`, `CREEP_MAX` | Creep step size and safety stops |
| `CLOSE_RISE`, `CLOSE_STEPS` | "Close but dim" black detection |

### Known limitations
- Getting home is dead reckoning - it doesn't look at the cards on the way back. Small turn errors add up over a long route, the randomised movement of the jitter helps cancel out some errors.
- The calibration depends on the room's lighting, so recalibrate colours at each new venue. Additionally the range of each colour is small, if the card is shaded significantly, the buggy will struggle to detect it. Solution is to recalibrate in lighting conditions.

---

## Grades for labs

### Nicholas Tsen

> <img width="1500" height="2000" alt="image" src="https://github.com/user-attachments/assets/d5561421-0772-4088-9ab1-92d029abbb23" />


### Azaan Yaqub

> Was not on my person today, will email to Paul Hooper today
