#import "../lib.typ": *

= The measurement algorithm <algorithm>

This chapter is for readers who want to know how the readings are obtained, or
need to adjust the detection. You don't need it for everyday measurements.

tg-expert uses the sound of the escapement to measure the rate, the beat error
and the amplitude. It compares several beats to distinguish tic from toc.
Their sounds must repeat clearly enough, so good microphone contact
often helps more than changing algorithm settings.

== How the measurement is obtained

=== The signal used for measurement

Before measuring, the program filters slow vibration and forms an envelope
that brings out each beat's sounds. Full mode also removes unusually
energetic passages to reduce interference. Noise suppression cannot itself
distinguish interference from a very strong tick: if genuine beats disappear,
check its threshold.

Detection compares the signal with time-shifted copies to find regular
repetition. A louder recording does not necessarily give a better measurement.

=== Beat rate and rate

The measured period is a complete *tic-to-tic* cycle: *7200/bph seconds*.
The average interval between adjacent beats is half that, *3600/bph seconds*.
At 14400 bph, for example, the cycle lasts 500 ms, with an average 250 ms
between tic and toc.

If you know the beat rate of the movement, select it, so that the program
searches near that period. #ui[auto] estimates the rhythm and matches it to the
nearest preset.
Check an unexpected result against the watch's specifications: even a stable
estimate can represent the wrong rhythm. The estimate marked with \~
does not change the beat rate you selected.

RATE shows how much the watch gains or loses relative to that nominal
rhythm. It also depends on the sound card's clock accuracy; @calibration
explains how to correct for it.

Full mode analyzes the last 2, 4, 8 and 16 seconds of sound; Light mode the last
1, 2, 4 and 8.
Results are selected for stability. After changing settings, wait until
these windows have filled again.

=== Waveforms and beat error

The waveforms bring many cycles together in one image. The highest values
at each position are discarded before averaging to reduce isolated impacts.
The display represents a typical sound, not a recording of one individual tick.

Toc is located near the middle of that cycle. Unequal tic-to-toc and
toc-to-tic intervals produce beat error. Widening this search may help with
genuinely uneven beats, but does not correct a steady gain or loss.

=== Amplitude and paperstrip dots

Amplitude is estimated from acoustic lift time and the selected lift angle,
which must suit the movement. The detector checks that tic and toc estimates
exceed the minimum, stay below 360° and do not disagree too much.
Even so, a plausible number does not prove that the right pulses were identified.

Detected lift times also refine B.E. and the timing of paperstrip dots.
Without amplitude, a preliminary beat error is still shown. If tic and toc
cannot be separated but the period is stable, RATE is still updated ("Rate
only"), without beat error, amplitude or new dots.

Dots are found individually, so some may be missing even with a recognized
rhythm, particularly before enough audio is available around a beat.

== Full and Light modes <modes>

Full mode is the default and the usual choice. Light mode reduces processing load
and gives earlier readings, but is generally less stable and more sensitive
to noise: it processes half the samples and skips interference suppression.

To change the mode, check or uncheck #ui[Light algorithm] on the #ui[Basic] tab
of #ui[Algorithm configuration…]. In Light mode the three noise suppression
controls are inactive, but keep their values.

== Configuration parameters <algorithm-configuration>

#note(color: orange)[*For experienced users:* change algorithm parameters only
if you understand what they control and how they affect detection. Otherwise,
leave them at their defaults. Changing settings by trial and error can produce
incorrect readings that still look plausible.]

=== Dialog, levels and applying changes

Open #ui[Algorithm configuration…] from the #ui[Settings] menu to find these settings.
#ui[Basic] has the choice of Light mode; #ui[Advanced] shows the six more
commonly useful movement controls. To investigate a particular stage,
#ui[Show Expert settings] adds sixteen more under the same headings.
Changing which controls are shown does not change or apply their values.

You can fold each group; hover over a parameter or focus its control for its
help and default value. Values that differ from their defaults are highlighted for easy
review. The beat rate and the lift angle stay in the top bar, and the
sample rate in the audio settings. #ui[Calibration] has its own tab, described in
@calibration-parameters.

- #ui[Apply] applies changes and saves them, leaving the dialog open.
- #ui[Save] also applies and saves, then closes the dialog.
- #ui[Reset to defaults] resets the movement controls and the mode.
  It resets calibration controls only while calibration editing is enabled.
  The reset is not applied until you choose #ui[Apply] or #ui[Save].
- #ui[Cancel] discards unapplied edits, but cannot undo an earlier #ui[Apply].

#note[Applying changes restarts the analysis and clears the Trend of the current
run. To keep that Trend, press #ui[Pause] first: the run then goes to its own
tab. To compare readings only, take a snapshot.]

If the configuration cannot be saved, an error is shown and the changes are not
applied.

=== Units, ranges and stored values

Use the tables to check the original value and the available adjustment
range. Pay particular attention to *± ms*: 20 means 20 ms on each side,
not a 20 ms search in total. Without ±, milliseconds describe a window or
segment length. *×* is a multiplier; each percentage refers to the quantity
being compared. Amplitude is in degrees, while calibration also uses seconds
and s/d. All numeric values use a decimal point.

A value within its range is not always enough: after conversion to samples,
the windows must fit the available audio. The program checks that at least
one noise reference segment remains, that there is room for smoothing, and
that calibration positions are ordered within the middle of the folded second.

The settings file stores changes under `[algorithm]`, using the keys in the
tables.
Returning a parameter to its default removes that entry, leaving only
customizations. Valid older settings and unknown keys are retained.
An invalid older value produces a warning and measurement uses the default.
Saving movement settings does not overwrite locked, unedited calibration values.

=== Advanced movement controls

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parameter], [Settings file key], [Default], [Range]),
  [Audio and envelope cutoff (Hz)], [`filter`], [3000], [500–5000],
  [Noise rejection threshold (× reference)], [`noise_threshold`], [2], [1–3],
  [Period search half-width (± ms)], [`guess_search`], [20], [10–30],
  [Opposite-beat search half-width (± ms)], [`be_search`], [20], [10–30],
  [Amplitude smoothing strength (%)], [`amp_smooth_strength`], [85], [0–100],
  [Minimum accepted balance amplitude (°)], [`amp_min`], [135], [90–135],
)

/ Audio and envelope cutoff:
  If the recording picks up slow vibration, a higher cutoff can help reject
  it while retaining finer envelope detail. The same value controls the
  audio high-pass and envelope low-pass; it is not a volume control.
/ Noise rejection threshold:
  Full mode mutes passages whose energy exceeds this multiple of the
  reference. If strong genuine ticks disappear, try raising it:
  *higher values mute less*. Lowering it strengthens rejection.
  There is no independent Off setting, and it has no effect in Light mode.
/ Period search half-width:
  Allows for a watch whose period differs from nominal. With a
  selected beat rate, the center is 7200/bph seconds: at 14400 bph and ±20 ms, the search
  covers 480–520 ms, not 230–270. Widen it if the real cycle falls outside
  that window. It is also used with #ui[auto], to check the candidates.
/ Opposite-beat search half-width:
  Toc is sought near the middle of the measured cycle. More room may help
  with genuinely uneven tic/toc timing, but also allows an unrelated peak
  to be chosen and distort beat error. A steady gain or loss is not a reason
  to widen this search.
/ Amplitude smoothing strength:
  Controls smoothing before the lift-pulse search. At 0% the unsmoothed
  waveform is used; 100% is the full smoothing. Higher values can
  reduce ripples but may also merge nearby features, such as a short
  unlocking sound with the impulse after it: the lift then starts too late
  on that beat, which raises its amplitude and the beat error.
/ Minimum accepted balance amplitude:
  You can lower this for a genuinely low-amplitude movement. Both tic and
  toc estimates must exceed it; lowering it does not help identify the
  pulses more accurately. The tic/toc views expand leftward when the
  selected minimum requires it, and the full-period highlights follow.
  That expansion changes the display, not the evidence for a correct detection.

=== Expert movement controls

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parameter], [Settings file key], [Default], [Range]),
  [Noise energy window (ms)], [`noise_window`], [20], [10–30],
  [Noise reference segment length (ms)], [`noise_segment`], [500], [300–700],
  [Period refinement half-width (± ms)], [`period_refine`], [20], [10–30],
  [Minimum shorter-period peak (%)], [`harmonic`], [90], [80–100],
  [Double-trigger check threshold (%)], [`double_trigger`], [20], [10–30],
  [Tic/toc alignment smoothing (ms)], [`tic_smoothing`], [0.5], [0.1–1],
  [High samples discarded per phase bin (%)], [`trim`], [20], [10–30],
  [Trace event search half-width (± ms)], [`event_search`], [20], [10–30],
  [Amplitude smoothing window (ms)], [`amp_smoothing`], [1], [0.5–2],
  [Final pulse group threshold (% of peak)], [`amp_fall_threshold`], [75], [5–90],
  [Starting lift-pulse threshold (% of peak)], [`amp_initial`], [1], [0.1–5],
  [Lift-pulse background multiplier (×)], [`amp_noise`], [1.4], [1.2–2],
  [Lift-pulse threshold ceiling (% of peak)], [`amp_limit`], [20], [10–30],
  [Maximum tic/toc amplitude difference (°)], [`amp_difference`], [60], [60–100],
  [Silence after an isolated onset sound (ms)], [`amp_onset_gap`], [1], [0.2–5],
  [Shortest lift-pulse onset sound (% of shortest lift)], [`amp_onset_burst`], [40], [0–80],
)

/ Noise energy window:
  This is how much audio goes into each local energy measurement. A longer
  window lets a short impact influence more time. Consider it alongside
  the noise threshold when examining which passages are muted; it operates
  only in Full mode.
/ Noise reference segment length:
  The reference is not average microphone volume. Each segment contributes
  its highest local energy, then the median of those maxima is taken.
  Longer segments leave fewer reference measurements in each block.
  Like the other noise controls, it has no effect in Light mode.
/ Period refinement half-width:
  Once the period is found, the program refines it by seeking later correlation
  peaks near their predicted positions. This margin belongs to that second
  search. Widening it makes sense if the correct peak is outside; otherwise
  it may allow a neighboring peak to be chosen.
/ Minimum shorter-period peak:
  With #ui[auto], makes the choice of a shorter period more or less demanding.
  Its correlation peak must exceed this percentage of the original peak.
  Raising the percentage lets fewer shorter candidates through.
  These are correlation peaks, not the volume of microphone sounds.
/ Double-trigger check threshold:
  Helps decide whether to try a doubled period. Correlation near 1.5 times
  the candidate period is compared with correlation at that period;
  a ratio below the threshold requests the doubled-period check.
  Raising it makes that check more likely, rather than setting another
  volume threshold. This control and the preceding one also affect
  the estimate marked with \~, but not the main search around a selected
  beat rate.
/ Tic/toc alignment smoothing:
  The combined tic/toc envelope is smoothed before the timing reference
  is chosen. More smoothing removes fine detail but can move the alignment
  point. A cleaner-looking image alone is not a reason to increase it.
/ High samples discarded per phase bin:
  When building the representative waveform, the highest samples at each
  position are removed before averaging cycles. Raising the percentage
  reduces isolated impacts, but also gives unusually loud beats less
  weight. The discarded count is rounded up; even a small bin retains
  at least one sample.
/ Trace event search half-width:
  If dots are missing, more room around each predicted beat may recover
  them. It may also select another acoustic feature from the same tick.
  This setting affects individual paperstrip dots, not the initial
  period search.
/ Amplitude smoothing window:
  The detector looks for pulses in a smoothed waveform. A wider window
  may remove ripples, but can also merge nearby features and make them
  harder to identify.
/ Final pulse group threshold:
  Each contiguous pulse group near a beat is bounded by this percentage of
  its peak. Only groups that can end a lift time within the accepted
  amplitude range (from the minimum amplitude to 360°) are considered, and
  up to four of the strongest of them are kept for each beat; groups weaker
  than this percentage of the strongest one are ignored. The
  tic and toc groups whose amplitudes agree best, within the accepted range,
  are used, and the first local maximum of each group is the amplitude
  endpoint. This copes with a final pulse that is quieter than the impulse
  sound before it, and with a final pulse that has a double maximum. A group
  weaker than a quarter of the strongest sound of its beat is never used, so
  that noise before the beat is not taken for a final pulse; and lift pulses
  that would give a beat error beyond the opposite-beat search half-width are
  refused, so that the search goes on with a higher threshold. A lower
  value can merge neighboring sounds; a higher value can exclude an earlier
  peak. If no group can be separated inside the search window, amplitude is
  unavailable.
/ Starting lift-pulse threshold:
  This is the search's starting point, expressed as a percentage of the
  strongest smoothed waveform peak. It is not always the threshold used:
  if the background-based calculation gives a higher value, the search
  starts there instead.
/ Lift-pulse background multiplier:
  The estimated background is multiplied by this value to obtain a
  detection threshold. Raising it makes weak features harder to accept
  as lift pulses; it does not increase the recorded signal.
/ Lift-pulse threshold ceiling:
  The search tries increasing thresholds until it reaches this percentage
  of the peak. A higher ceiling allows trials at higher thresholds, not
  a higher maximum amplitude. If the starting threshold already reaches
  the ceiling, no trials at a lower threshold are made.
/ Maximum tic/toc amplitude difference:
  For the pair to be accepted, the difference between its amplitudes must
  be less than this limit. Raising it lets them disagree more; it does
  not make them more accurate. Even a pair that passes can come from
  incorrectly identified pulses.
/ Silence after an isolated onset sound and shortest lift-pulse onset sound:
  Unlocking and impulse are one continuous sound. A short sound before the
  beat that falls back to the background level, such as a click of noise,
  is not the start of the lift. When the sound found as the onset lasts
  less than the given percentage of the shortest possible lift time (the
  one of a 360° amplitude) and is followed by the given silence, it is
  skipped and the onset is searched after it. Only the length of the onset
  sound counts, not how loud the later sounds are: the silence before the
  loud drop of a pocket or table clock does not matter. If skipping leaves
  no acceptable amplitude, the onset as found is used. 0% turns this off;
  a higher percentage can skip a weak but real unlocking that is followed
  by a silence.

=== Calibration controls <calibration-parameters>

You normally do not need to change these values. If you do, stop calibration
first. On the #ui[Calibration] tab,
#ui[Edit calibration settings (Expert)] enables the six controls.
Unchecking it locks them without discarding or applying edits.
Keep editing enabled if you want #ui[Reset to defaults] to include these
controls.

These settings belong to the quartz reference, not the movement you will
measure afterwards. The reference still ticks once per second; the program
combines those sounds into a one-second waveform and follows their timing
drift to calculate the cal value. Check the placement and the noise (see
@calibration) before adjusting anything here.

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parameter], [Settings file key], [Default], [Range]),
  [Observation count], [`cal_count`], [900], [300–3600],
  [Calibration edge threshold (%)], [`cal_edge`], [5], [3–10],
  [Minimum observation interval (s)], [`cal_interval`], [0.9], [0.5–2],
  [Fit acceptance precision (s/d)], [`cal_precision`], [0.1], [0.1–0.5],
  [Lower position in folded second (%)], [`cal_lock_low`], [40], [35–45],
  [Upper position in folded second (%)], [`cal_lock_high`], [60], [55–65],
)

/ Observation count:
  This is how many valid observations are collected before calculating
  the fit. It is not a duration in seconds: increasing the count usually
  means keeping the reference undisturbed for longer.
/ Calibration edge threshold:
  Helps locate the start of the reference pulse. The threshold is placed
  above the surrounding background maximum by adding this percentage
  of the gap to the folded pulse peak. It is neither absolute microphone
  volume nor a position within the second.
/ Minimum observation interval:
  Prevents observations from being accepted too close together. More than
  this time must pass since the previous one. It does not guarantee that
  update rate: missed pulses or a longer interval extend collection.
/ Fit acceptance precision:
  This is the uncertainty allowed for accepting calibration. The calculated
  uncertainty must fall below it, in s/d. Raising it permits a less
  precise fit, but neither improves the reference nor sets the cal value.
/ Lower position in folded second:
  Marks the beginning of the region that may contain the reference peak;
  the selected rising edge must come after this position. The usual 40%
  means 400 ms into the one-second waveform, not the time between observations.
/ Upper position in folded second:
  Closes the allowed region for the reference peak. The default 60% means
  600 ms into the one-second waveform. Together with the lower bound,
  it defines where the peak is expected, rather than adding another
  edge-detection threshold.

== The diagnostic view <diagnostic-view>

While #ui[Algorithm configuration…] is open, the real-time tab shows how the
sound is processed, stage by stage. Wait for the next measurement to see it.
Closing the dialog restores the previous view. The diagnostic view uses more
CPU and memory, is not saved, and does not change the results.

#shot("algorithm-diagnostic.png", [The diagnostic view of a watch with a good signal.], width: 85%)

- #ui[Display options] selects the stages to show, each with its color.
- *The time graph* shows up to the last second of sound. All stages share one
  scale. Times are relative to the tic or, if it is not known, to the end of
  the sound. #ui[Time window] and the slider beside it choose the part shown;
  areas without captured sound are blank. In Light mode there is no noise
  suppression stage.
- *The tic and toc graphs* show the folded waveform and the output of the
  amplitude detector, each on its own vertical scale. The threshold shown is the
  last one tested, even if the amplitude was rejected.
- #ui[Lift interval] shows, for accepted amplitudes, a double arrow over the
  measured lift time, with the amplitude of that beat. It goes from the detected
  peak near unlocking to the first local maximum of the final pulse group. These
  are acoustic references: they do not prove which mechanical event made the
  sound.
- *Autocorrelation* has its own axis, the time shift.

== Try one change at a time

1. Start with the defaults, the correct beat rate and lift angle, and clean audio. Improve
  microphone contact before relaxing detection. Take a snapshot for comparison.
2. Identify the failing stage and change one relevant control. Apply it,
  wait for stable readings, then compare: don't trust the first plausible number.
3. Keep the change only if it helps; otherwise reset and apply again.
  Calibration resets require its edit checkbox to be enabled.

For rate-only work, leave lift-pulse controls at defaults. For a genuinely
low-amplitude movement, try the Advanced minimum first, rather than several
pulse thresholds. Acceptance is not proof of accuracy.
