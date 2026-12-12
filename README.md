This project's source code was AI-generated using ChatGPT.

Tested with the Yamaha KU100 and Paradiddle on Windows 10.
Compatibility with other pedals and USB audio interfaces
is not guaranteed. Use at your own risk.

# PiezoPedalUSB2loopMIDI
A lightweight, piezo drum pedal to MIDI converter for Windows using a USB audio interface (such as a 6.35mm jack to USB connector) and loopMIDI. MIDI output is routed through loopMIDI. Designed for Windows 10. Use cases include virtual instruments without requiring a dedicated drum module, and Paradiddle VR. Tested with Yamaha KU100 and Paradiddle.

KU100 Audio-to-MIDI v0.2 — Windows 10/11, C++20 source
=====================================================
Experimental prototype for converting a piezo pedal's USB audio signal into
MIDI Note On / Note Off messages for Paradiddle. No KAT or DAW needed.

IMPORTANT: The USB guitar cable must be electrically suitable for the pedal.
Its input limits and long-term reliability with a piezo are not established by
this software. Start gently; verify the cable specifications before hard hits.
This program does not play audio, record files, or change the Windows input gain.

BUILD
1. Install Visual Studio Build Tools with the Desktop development with C++
   workload (MSVC and Windows 10/11 SDK), if not already installed.
2. Extract this ZIP, open 'x64 Native Tools Command Prompt for VS', cd to the
   extracted folder, and run build.cmd.
3. Run ku100-midi.exe from the same terminal.
   This package contains source, not a Windows executable. Windows capture and
   MIDI integration have not been compiled or tested on actual Windows hardware.

NEW IN V0.2: DYNAMIC VELOCITY
At startup, select a peak window of 0-5 ms (default 3). A setting of 0
preserves original fixed-velocity behavior (default 110). With a nonzero
window, set the minimum velocity (default 15) and full velocity peak in dBFS
(default -12). The same trigger detector still accepts onsets as in v0.1.
The program measures the maximum filtered absolute amplitude for the chosen
window, starting at each accepted onset, then maps its level logarithmically
from the detection threshold (minimum velocity) to the full velocity peak
(velocity 127). It sends MIDI immediately when the measurement is complete.
The effective full velocity peak is never less than 3 dB above the threshold.
The displayed 'full' is this effective level. Hit dB and vel hold the last
accepted hit's peak and velocity (in fixed mode, hit dB is the onset level).
Diagnostic mode also computes and displays velocities.

CALIBRATION
Keep the working threshold and retrigger gap from v0.1. Press the pedal
softly, normally, and firmly. Watch 'vel' and 'hit dB' after each press.
',' lowers the full velocity peak 3 dB, giving higher velocities.
'.' raises the full velocity peak 3 dB, giving lower velocities.
If normal hits are too quiet, press ','; if too many hits reach 127, press '.'.
If even a gentle hit is too loud, raise the full velocity peak or restart
with a lower minimum velocity. If a normal hit never registers, adjust
threshold separately; velocity scaling will not fix a missed onset.
Peak tracking is bounded by the cooldown; both use sample-based timing.
An audio discontinuity cancels an incomplete peak. A short peak window can
underestimate late peaks; use a longer window if needed. It adds up to the
selected window of sample time; capture packet scheduling can add more wall
clock time. Clipping, gain control and USB input processing may limit dynamic
range. The sensor measures electrical amplitude, not literal foot force.
The new controls and device selections are not persisted between runs.

TEST AUDIO FIRST
1. Select the USB guitar cable's recording device by its number.
2. Select -1 for diagnostic-only mode (no loopMIDI needed yet).
3. With the pedal untouched, observe the peak dBFS range. Press the pedal 20
   times normally and compare the hit counter. Peak is max filtered amplitude
   over each 100 ms display interval; very brief readings may disappear quickly.
4. '-' lowers the threshold 3 dB (more sensitive), '+' raises it. Default -40
   dBFS. Keep threshold above the highest idle peak and below the softest hits.
   '[' reduces dead time by 5 ms; ']' increases it. Start at 30 ms. R clears
   counters. Q or Ctrl+C exits. The program doesn't save settings yet.
5. If extra hits appear, raise threshold or increase dead time. If rapid clean
   strikes are missed, try a shorter dead time, e.g. 15–20 ms, provided there
   are no doubles. If misses persist, inspect the audio signal, input gain and
   pedal return; the software cannot reconstruct pulses absent from the input.
   Clips counts frames with near-full-scale raw samples. Glitches counts WASAPI
   discontinuity notifications (the first packet can count as one).

CONNECT PARADIDDLE
1. Install and launch loopMIDI (https://www.tobias-erichsen.de/software/loopmidi.html).
2. Create a port called KU100. Leave loopMIDI running.
3. Close and reopen ku100-midi.exe; choose your audio device and KU100 as MIDI
   output. Use note 36, channel 10, and the velocity settings below.
4. Open/restart Paradiddle, select KU100 under MIDI Input, enable MIDI In on
   your virtual kick drum, and assign note 36 (or use Learn).
5. Do not select KU100 as an output in Paradiddle, to avoid a MIDI feedback loop.
   A Note Off about 12 ms after each Note On is normal. No signal is routed to
   speakers by this application.

DESIGN AND LIMITATIONS
Uses native WASAPI event-driven shared capture; attempts IAudioClient3 minimum
supported shared engine period, falls back to ordinary shared capture. The
reported endpoint buffer is not a measured latency. Audio driver processing,
USB buffering, scheduling, virtual MIDI and game/audio playback add latency.
Uses WinMM MIDI, optional peak-based velocity or immediate fixed velocity, with 6 dB
hysteresis, a 2 ms quiet rearm interval and adjustable minimum hit spacing.
20 Hz high-pass filters DC/low frequency drift. Max magnitude across channels.
Monitor output runs in a separate thread. No GUI, automatic calibration, or measured end-to-end latency yet. This is not hard-real-time software.

TEST DETECTOR (optional)
cl /nologo /std:c++20 /EHsc test_trigger.cpp /Fe:test_trigger.exe
 test_trigger.exe
cl /nologo /std:c++20 /EHsc test_velocity.cpp /Fe:test_velocity.exe
 test_velocity.exe
Synthetic unit tests cover noise rejection, repeated hits, rearming, cooldown,
discontinuity recovery, peak window timing, velocity mapping, and fixed mode. They do not validate the Windows I/O integration.

API references:
https://learn.microsoft.com/en-us/windows/win32/coreaudio/capturing-a-stream
https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-initializesharedaudiostream
https://learn.microsoft.com/en-us/windows/win32/multimedia/querying-midi-devices
