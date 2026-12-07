#import "../lib.typ": *

= Troubleshooting <troubleshooting>

== No input

*The message "No audio input could be opened." appears at start.*

- Open the audio settings and choose another audio system or input device.
- Check that the operating system sees the microphone, and that it isn't
  muted or disabled.
- Check that no other program uses the input exclusively.

*The meter in the audio settings doesn't move.*

- The wrong device is selected, or its gain is at zero. Tap the microphone
  and see whether the meter reacts.

*Windows: microphone access.* Windows 10 and 11 can block desktop programs
from the microphone. Open *Settings > Privacy & security > Microphone* and
turn on both *Microphone access* and *Let desktop apps access your
microphone*. Then restart tg-expert.

*Windows: WDM-KS inputs.* The WDM-KS audio system lists many inputs, and
some of them can't be opened, or open but deliver silence. If an input under
WDM-KS fails, choose the same device under WASAPI or MME instead. MME is the
most compatible choice.

*Windows: "enhancements".* Some drivers apply noise suppression or automatic
gain to the microphone. Turn them off in the device properties in the Windows
sound settings.

*Linux: device busy.* If JACK or PipeWire-JACK is running, ALSA devices may
be busy. Choose JACK as the audio system, or stop JACK.

*macOS: no input.* Allow microphone access in *System Settings > Privacy &
Security > Microphone* for tg-expert or for the terminal that started it.

== Wrong beat rate

*The clock icon shows "!", BEAT shows a value marked with \~, or the rate is
absurd (hundreds of s/d).*

- With #ui[guess], the program may lock on the wrong beat rate when the
  signal is weak. Set the beat rate by hand if you know it.
- If you set the beat rate by hand, check it against the movement's data. 21600
  and 28800 bph are the most common values. An 18000 bph movement set to 21600
  is outside the range the program searches, so it normally shows *!* and no
  rate.
- A value marked with \~ is the beat rate the program finds by itself. Compare
  it with the movement's data.

== Unstable readings

*The rate jumps around, or the paperstrip is scattered.*

- Improve the signal first: move the microphone into contact with the case,
  reduce room noise, and adjust the gain. See @microphone.
- Check the waveform panels. Sharp, separate clicks mean a good signal.
- Turn off Light mode if it is on (see @modes).
- Don't touch the watch or the desk during the measurement.
- Some instability is the watch itself. A worn or dirty movement varies from
  beat to beat. The σ on the #ui[Trend] page shows how much.

*The amplitude is missing or implausible.*

- Check the lift angle.
- Improve the microphone contact. The amplitude needs both the first, weak sound
  of each beat (unlocking) and the last, strong one (locking) to be clear. A
  weak or noisy signal can give a stable rate but no reliable amplitude.

*The rate is steady, but does not match what the watch really gains or loses.*

- Calibrate the sound card (see @calibration), and calibrate again after
  changing the audio input or the sample rate.
