Designed mainly for use with Paradiddle VR in mind, though it likely has other uses involving MIDI.

[Download ku100-midi.exe](https://github.com/ByNotDying/PiezoPedalUSB2loopMIDI/releases/latest/download/ku100-midi.exe)

Setup a midi channel in loopMIDI (https://www.tobias-erichsen.de/software/loopmidi.html) first, then run the executable and follow the instructions.

# PiezoPedalUSB2loopMIDI

A lightweight, velocity-sensitive piezo drum pedal to MIDI converter for Windows using a USB audio interface (such as a 6.35 mm / 1/4-inch guitar-to-USB input cable). MIDI output is routed through [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html).

Designed for VR drumming and virtual instruments without requiring a dedicated drum module, Arduino, or DAW. Tested with the Yamaha KU100 kick pedal and the PCVR version of [Paradiddle](https://paradiddleapp.com/).

**Current version:** 0.2 · **Language:** C++20 · **Platform:** Windows 10 (x64); Windows 11 is also targeted but has not been separately verified.

## Disclaimer

This project's source code was AI-generated using ChatGPT.

Hardware compatibility is not guaranteed. Piezo sensors can generate voltage spikes; use an audio interface rated to handle the pedal's output signal. A guitar-to-USB cable that works in practice is not necessarily electrically rated for every piezo trigger. Do not connect a piezo directly to USB power or data pins. Use at your own risk.

## How it works

```text
Piezo drum pedal
       |
       v
USB audio input cable / interface
       |
       v
PiezoPedalUSB2loopMIDI (WASAPI audio capture + trigger detection)
       |
       v
loopMIDI virtual MIDI port
       |
       v
Paradiddle / DAW / virtual instrument
```

The program captures the pedal's analog signal after digitization by the USB audio interface, detects hits, measures their peak amplitude, and sends MIDI Note On and Note Off messages. MIDI velocity is calculated from the signal strength. The program itself does not generate drum sounds.

### Features

- Real-time audio capture using native Windows WASAPI and MIDI output using WinMM.
- Adjustable trigger sensitivity, retrigger delay, and velocity scaling.
- Dynamic or fixed MIDI velocity, with configurable MIDI note and channel.
- Live signal level, hit counter, velocity, and error indicators.
- Audio-only diagnostic mode for testing without loopMIDI.
- No external C++ libraries or VST host required.

## Requirements

- Windows 10 PC (x64).
- A compatible piezo-based drum pedal or trigger. The Yamaha KU100 has been tested; other models are unverified.
- A suitable USB audio **input** interface. For the KU100, the tested type of connector is a 6.35 mm-to-USB guitar audio capture cable. A passive connector or USB headphone-output adapter will not work. Other jack sizes may work if the interface is electrically compatible.
- [Download loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) by Tobias Erichsen (required for the virtual MIDI routing described here).
- [Visual Studio or Visual Studio Build Tools](https://visualstudio.microsoft.com/downloads/) with the **Desktop development with C++** workload, MSVC C++20 support, and a Windows SDK, to compile the program.
- An application that accepts MIDI input, such as Paradiddle or a DAW with a virtual drum instrument.

## Build and run

1. On GitHub, select **Code > Download ZIP** and extract the archive, or clone the repository.
2. Open **x64 Native Tools Command Prompt for VS** from the Windows Start menu. If you already have Visual Studio, you can also open **Tools > Command Line > Developer Command Prompt**, then run:

   ```bat
   call "%VSINSTALLDIR%VC\Auxiliary\Build\vcvars64.bat"
   ```

3. Navigate to the extracted project directory and build:

   ```bat
   cd /d "C:\path\to\PiezoPedalUSB2loopMIDI"
   build.cmd
   ```

4. Start the program:

   ```bat
   ku100-midi.exe
   ```


## Setup with loopMIDI and Paradiddle

### 1. Connect and check the pedal

Connect the pedal to the compatible USB audio input interface, then connect the interface to the PC. In Windows **Settings > System > Sound > Input**, select the USB audio device and check that normal pedal presses register. The device may appear as `Microphone (USB Audio Device)` or a similar name.

### 2. Create a virtual MIDI port

1. [Download and install loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html).
2. Open loopMIDI.
3. In the **New port-name** field, enter `KU100` (or another name of your choice).
4. Click **+** to create the port.
5. Leave loopMIDI running in the background. Closing its configuration window normally minimizes it to the system tray.

### 3. Configure the converter

Start `ku100-midi.exe` after creating the port. If the program was already running, restart it so it can discover the new MIDI device.

| Startup prompt | Recommended selection |
| --- | --- |
| Audio input number | Number corresponding to your USB audio input device |
| MIDI output number | Number corresponding to the `KU100` loopMIDI port |
| MIDI note | `36` (bass drum) |
| MIDI channel | `10` |
| Peak window (ms) | `3` |
| Minimum velocity | `15` |
| Full velocity peak (dBFS) | `-12` |

Press Enter to accept a prompt's default where appropriate. Device numbers vary between PCs, so select by name. In particular, MIDI output defaults to `-1` (diagnostic only); explicitly choose the loopMIDI port to send MIDI.

Press the pedal and check that the converter's hit counter and loopMIDI's **Total data** counter increase.

### 4. Configure Paradiddle

1. Open or restart the PCVR version of Paradiddle after creating the virtual port.
2. Navigate to **Options > MIDI** and select `KU100` as the MIDI **input** device.
3. Press the pedal and check that MIDI messages appear in the MIDI Monitor.
4. Open the virtual bass drum's settings and enable **MIDI In**.
5. Assign MIDI note `36`, or use **Learn** and press the pedal.
6. Do not select the same port as a MIDI output in Paradiddle; this can cause a feedback loop.

Keep both the converter and loopMIDI running while playing. For other MIDI-compatible applications, select the same virtual port as the application's MIDI input and map the incoming note to the desired instrument or action.

## Calibration and controls

The initial detection threshold is `-40 dBFS` and the initial retrigger gap is `30 ms`. These are starting values; different pedals and interfaces may require adjustment. Settings are not saved between sessions.

| Key | Action |
| --- | --- |
| `-` | Increase trigger sensitivity (lower threshold by 3 dB) |
| `+` | Decrease trigger sensitivity (raise threshold by 3 dB) |
| `[` | Reduce minimum hit spacing by 5 ms |
| `]` | Increase minimum hit spacing by 5 ms |
| `,` | Increase MIDI velocity (lower full-velocity peak by 3 dB) |
| `.` | Decrease MIDI velocity (raise full-velocity peak by 3 dB) |
| `R` | Reset counters and last-hit readings |
| `Q` or `Esc` | Quit |

The velocity controls apply to dynamic velocity mode. To test the pedal without sending MIDI, select `-1` as the MIDI output at startup. Press the pedal 20 times and compare the hit counter to the number of actual presses. Keep the detection threshold above the idle noise floor but below the level of the softest intended hits.

In dynamic mode, the program measures peak amplitude over a short window (0–5 ms, default 3 ms) and maps the resulting dBFS value to MIDI velocity. Setting the window to `0` instead enables immediate fixed-velocity mode (default velocity 110), which avoids the peak measurement delay.

## Troubleshooting

| Problem | Suggested adjustment |
| --- | --- |
| USB audio device not listed | Check Windows recording devices, microphone access permissions, and the USB connection. |
| Soft presses are missed | Press `-` to increase sensitivity; check Windows input gain and the captured signal. |
| One press registers multiple hits | Press `]` to increase retrigger spacing, or `+` to decrease sensitivity. |
| Fast repeated presses are missed | Try a shorter retrigger gap using `[`. Check for double triggers afterward. |
| Most velocities are too low | Press `,` to increase output velocity. |
| Most velocities are 127 | Press `.` to reduce output velocity; check for input clipping. |
| loopMIDI port is not listed | Create the port, leave loopMIDI running, and restart the converter. |
| MIDI messages arrive but no drum sounds | Check the virtual drum's MIDI In setting and note mapping. A Note Off following a hit is normal. |
| Noticeable delay | Compare pedal input with keyboard/controller input and direct PC audio versus VR headset audio. Try a shorter peak window or fixed velocity to isolate the converter's contribution. |

## Limitations

- Currently a console application with one configured MIDI note and channel per running instance.
- The tested setup is the Yamaha KU100 with a USB guitar audio capture cable and Paradiddle. Other hardware and applications are potential use cases, not verified configurations.
- Capture uses event-driven WASAPI shared mode and attempts the lowest supported shared engine period. Actual latency depends on the audio interface, driver, Windows buffering, MIDI routing, and the receiving application's audio playback. End-to-end latency has not been formally measured.
- Dynamic velocity measures electrical signal amplitude, not physical force directly. Input clipping, gain processing, or mechanical rebound can affect results.
- loopMIDI is a separate installation; the converter does not create its own virtual MIDI port.

## Source and tests

| File | Purpose |
| --- | --- |
| `main.cpp` | Windows audio capture, MIDI output, and console interface |
| `trigger.hpp` | Trigger detection, hysteresis, and retrigger suppression |
| `velocity.hpp` | Peak measurement and MIDI velocity mapping |
| `test_trigger.cpp` | Synthetic trigger detection tests |
| `test_velocity.cpp` | Synthetic velocity detection tests |
| `build.cmd` | MSVC build script |

Optional tests, from the same Visual Studio command prompt:

```bat
cl /nologo /std:c++20 /EHsc test_trigger.cpp /Fe:test_trigger.exe
test_trigger.exe
cl /nologo /std:c++20 /EHsc test_velocity.cpp /Fe:test_velocity.exe
test_velocity.exe
```

These tests exercise the detection logic, not the full Windows audio/MIDI pipeline.

### References

- [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html)
- [Paradiddle](https://paradiddleapp.com/)
- [Microsoft: Capturing a Stream (WASAPI)](https://learn.microsoft.com/en-us/windows/win32/coreaudio/capturing-a-stream)
- [Microsoft: IAudioClient3::InitializeSharedAudioStream](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-initializesharedaudiostream)
- [Microsoft: Querying MIDI Devices](https://learn.microsoft.com/en-us/windows/win32/multimedia/querying-midi-devices)
