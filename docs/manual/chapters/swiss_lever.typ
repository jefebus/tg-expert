#import "../lib.typ": *
#import "../diagrams.typ": pulses-diagram, sound-diagram

= The sound of the Swiss lever escapement <swiss-lever>

This chapter explains what the waveforms represent, how they relate to the Swiss lever escapement, and how to tell whether a measurement is reliable. It is background reading: you don't need it for everyday measurements.

The main idea is that a tic or a toc is not a single impact. Each beat contains several mechanical actions occurring very close together. Three main acoustic pulses can usually be identified in the sound. tg-expert processes the whole sound of the beat and extracts repeatable timing references from it.

== How the escapement makes the tic and the toc

The Swiss lever escapement connects the going train, which delivers energy from the mainspring, to the regulating organ formed by the balance wheel and hairspring. During each beat, the balance impulse jewel moves the pallet fork, the escape wheel is unlocked, an impulse is transmitted, and the escape wheel is locked again. During the following beat, the same sequence is repeated on the opposite pallet stone.

=== The five mechanical phases

#table(
  columns: (25mm, 50mm, 50mm, 50mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  align: (left, left, left, left),
  table.header(
    [Phase], [What happens], [Likely sound], [Diagram]
  ),

  [*1. Unlocking*],
  [The impulse jewel contacts the pallet fork. The pallet fork starts to rotate and the escape-wheel tooth leaves the locking face of the pallet stone.],
  [First sound, normally well defined in time but weaker than the final sound.],
  [#align(center, image("../images/fase_1.png", width: 50%))],

  [*2. Impulse*],
  [The tooth travels along the impulse face. Energy is transferred from the escape wheel to the pallet stone, pallet fork, impulse jewel, and finally to the balance wheel.],
  [A distributed and irregular pulse that may merge with the unlocking sound.],
  [#align(center, image("../images/fase_2.png", width: 50%))],

  [*3. Drop*],
  [At the end of the impulse, the escape wheel rotates freely through a small angle until the next tooth reaches the opposite pallet stone.],
  [The free motion itself produces little sound. The sound commonly associated with the drop is produced mainly at the end of this phase.],
  [#align(center, image("../images/fase_3.png", width: 50%))],

  [*4. Locking*],
  [The next tooth strikes the locking face of the opposite pallet stone and stops the escape wheel.],
  [A strong and abrupt impact.],
  [#align(center, image("../images/fase_4.png", width: 50%))],

  [*5. Run to the banking pin*],
  [After the initial locking contact, the tooth settles into lock and the pallet fork continues through a small angle until it reaches the banking pin.],
  [This occurs very close to locking. Locking and banking usually form one strong pulse.],
  [#align(center, image("../images/fase_5.png", width: 50%))],
)

The exact sequence is:

#align(center)[
  #box(fill: rgb("F3F5F7"), inset: 9pt, radius: 3pt)[
    *unlocking → impulse → drop → locking → run to the banking pin*
  ]
]

Locking begins before the pallet fork reaches the banking pin. These are successive events, but the interval between them is very short and their vibrations overlap in a conventional acoustic recording.

=== The three acoustic pulses

Watch timing literature usually describes three main acoustic pulses within each tic or toc:

+ *Unlocking.* The impulse jewel enters the pallet fork and starts the motion of the pallet fork. This first sound provides a precise timing reference, although it can be relatively weak.
+ *Impulse.* The escape-wheel tooth travels along the impulse face and the pallet fork transfers energy to the balance. The sound is less regular and does not always appear as an isolated peak.
+ *Locking and banking.* The drop ends when the next escape-wheel tooth reaches the locking face. Immediately afterwards, the pallet fork completes its motion against the banking pin. This third pulse is usually the strongest.

#pulses-diagram([The three acoustic pulses of a tic or a toc, simplified.])

The actual waveform contains bipolar oscillations, rebounds, and resonance tails. A short mechanical impact excites many frequencies in the movement, bridges, main plate, case, crystal, and the sensor itself. Therefore, the height of each peak depends not only on the mechanical contact but also on the contact point, watch position, microphone pressure, and frequency response of the recording system.

#note[Do not interpret each peak as a specific component. The waveform is the combined response of the escapement, movement, case, support, and microphone. The identification of unlocking, impulse, and locking is based on their timing. An individual oscillation in the waveform cannot be assigned unambiguously to a specific mechanical contact.]

=== Differences between tic and toc

Tic and toc correspond to alternating actions of the entry and exit pallets. Their timing should ideally be symmetrical around the balance wheel's equilibrium position, but their acoustic shape and electrical amplitude may differ. Possible causes include geometrical differences between the pallet stones, lock depth, watch position, and unequal transmission of vibrations to the microphone.

A difference in peak height between tic and toc does not by itself indicate a fault. Timing stability, repeatability in each direction, and the correct separation between the two events are more significant.

=== What is measured on the sound

#sound-diagram([How the rate, the beat error and the amplitude are obtained from the sound.])

== How tg-expert processes the sound

The tg-expert algorithm is derived from the open-source tg program. It does not operate as a classifier of mechanical components or escapement phases. Instead, it converts the audio into an envelope, searches for periodic repetition of the pattern, and measures timing references. @algorithm describes the settings of each step.

=== Processing steps

#table(
  columns: (12mm, 45mm, 99mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([No.], [Operation], [Purpose]),
  [1], [High-pass filter], [Reduces drift, slow vibrations, and handling noise.],
  [2], [Noise suppression], [Mutes passages with abnormally high energy. Full mode only.],
  [3], [Rectification], [Makes the whole signal positive.],
  [4], [Low-pass filter], [Extracts the time-domain envelope of the sound.],
  [5], [FFT-based autocorrelation], [Finds periodicity without requiring a fixed tic waveform.],
  [6], [Cycle folding], [Aligns many cycles to create a representative waveform.],
  [7], [Trimmed mean], [Discards the highest values (20% by default) to reduce the effect of accidental impacts.],
  [8], [Tic/toc separation], [Searches for the opposite beat close to half the period.],
  [9], [Lift time], [Locates the beginning and the end of the lift in each beat.],
  [10], [Template correlation], [Locates the individual beats drawn on the paperstrip.],
)

=== Filtering and envelope

The high-pass filter preserves fast impacts while reducing slow movement and drift. Rectification removes the sign of the vibration. The low-pass filter smooths the rectified signal and produces an energy envelope. Subsequent detection operates mainly on this envelope rather than on the individual high-frequency oscillations of the original audio signal.

This transformation improves robustness, but it also means that tg-expert does not attempt to explicitly separate unlocking, impulse, drop, locking, and banking.

=== Rate and period

The program calculates the autocorrelation of the envelope. A periodic signal resembles itself when shifted by a number of samples equal to its period, so the autocorrelation contains repeated peaks. The shifts examined reach two thirds of the sound analyzed, so that every one of them compares at least a third of it.

In each cycle the period and the beat are looked for in four lengths of sound at once. The longest one with a stable period is chosen, and the amplitude and the individual beats are obtained from that one only.

When you select the beat rate, the algorithm searches around the expected period. A watch running at 28800 bph makes eight beats per second:

$ 28800 / 3600 = 8 " beats/s" $

The separation between one tic and the following toc is approximately:

$ 1 / 8 = 0.125 " s" $

The period, from one tic to the next tic, is approximately 0.25 s. The program measures this period and searches for the toc near its middle.

Rate measurement depends primarily on the pattern repeating consistently. A recording can therefore produce a convincing rate measurement even when the initial unlocking sound is not perfectly distinguishable.

#note(
  [A good rate measurement does not automatically validate the amplitude measurement. The algorithm can track periodicity using a strong and stable part of the sound. Amplitude measurement, however, depends on correctly locating the timing boundaries of the lift interval.]
)

=== Beat error

Beat error describes how uneven the two alternating intervals are: from tic to toc, and from toc to the next tic. tg-expert compares them and reports B.E. as a positive value in milliseconds.

=== Amplitude

Amplitude is not calculated from the height of the sound waveform. tg-expert estimates the time during which the balance passes through the lift angle and combines this time with the lift angle configured for the movement.

The calculation assumes approximately sinusoidal balance motion. For the same lift angle, a balance oscillating with a high amplitude crosses the central region *at a higher speed*. Therefore:

- a short lift time corresponds to a higher amplitude;
- a long lift time corresponds to a lower amplitude.

The lift time of each beat is measured on a smoothed waveform:

+ *Start:* an early local maximum, after the sound rises above a threshold. It is
  normally near unlocking.
+ *End:* the first local maximum of the final pulse group. The loudest group is
  not always the last one, so up to four groups are compared for each beat, and
  the tic and toc groups whose amplitudes agree best are used.

If no acceptable pair is found, the amplitude is unavailable. Both points are
acoustic estimates, not proof of the exact instant of unlocking, locking or
banking.

#note(
  [*If the unlocking sound is missed, the amplitude is too high.* If the first sound remains below the detection threshold, tg-expert starts measuring too late. The estimated lift time becomes shorter and the formula produces an artificially high amplitude. The value may still look reasonable.]
)

The lift angle is also critical. Because it is a direct multiplier in the equation, a 4% error in the entered lift angle produces approximately a 4% error in the calculated amplitude, assuming the measured lift time remains unchanged.

=== What the algorithm distinguishes

#table(
  columns: (70mm, 86mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Element], [Treatment in tg-expert]),
  [Tic and toc], [They are located and kept separate.],
  [Three acoustic pulses], [They are not classified individually. They form part of a composite envelope.],
  [Peak height], [It affects detection and thresholding, but does not determine amplitude.],
  [Lift time], [It is estimated from the beginning of the sound and its final pulse group.],
  [Balance amplitude], [It is inferred from lift time, period, and the configured lift angle.],
)

== Is the measurement reliable?

Check this before you interpret the numbers.

#table(
  columns: (35mm, 61mm, 60mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Indicator], [Good measurement], [Questionable measurement]),
  [Background], [Low and stable between beats.], [Continuous noise, knocks, or changing noise level.],
  [Unlocking], [Visible, clean, and repeatable onset.], [Buried, intermittent, or varying onset.],
  [Final pulse], [Strong but not clipped.], [Flat top, clipping, or excessive resonance tail.],
  [Tic and toc], [Both are detected consistently.], [One disappears or changes continuously.],
  [Paperstrip], [Well-defined lines.], [Clouds, jumps or duplicate lines.],
  [Rate], [Stable over several measurement windows.], [Abrupt changes without a physical change in the watch.],
  [Amplitude], [Plausible and consistent over equivalent measurement windows.], [Large jumps while the rate remains stable.],
)

== What the sound cannot tell you

The tg-expert waveform can be used to assess periodicity, stability, and detection quality. It can also be used to relate the beginning of the acoustic event generally to unlocking, the intermediate region to impulse, and the final pulse to locking and banking. By itself, however, it cannot diagnose a specific component solely from an acoustic resonance or replace direct inspection of the escapement when the signal shows persistent abnormalities.

== References

1. Witschi Electronic AG. _Testing Methods for Mechanical Watches_. Büren an der Aare, 2025. Sections “Acoustic Measurement”, “The Beat Noise of the Swiss Lever Escapement”, “Rate Measurement”, “Beat Error”, and “Amplitude”.\
   #link("https://www.witschi.com/wp-content/uploads/firmwares/8Z1UtLGf/20251118_witschi_testing-methods-for-mechanical-watches_en.pdf")

2. Israel, Robin. “The Swiss lever escapement - Part 1: For everyone”. _R.I.O. Uhrenwerkstätte_, October 28, 2026.\
   #link("https://www.rio-uhren.de/en/blog/2026/10/28/schweizer-ankerhemmung/")

3. Velásquez Enriquez, Guido Alfonso. “The Beat Noise Of The Swiss Lever Escapement”. Video, October 21, 2013. Secondary source based, according to its description, on documentation from Witschi, Audemars Piguet, and timegrapher manuals.\
   #link("https://www.youtube.com/watch?v=_h6s_-78IwY")
