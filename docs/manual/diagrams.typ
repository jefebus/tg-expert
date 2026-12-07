// Drawings of the manual, with their texts in every language.

#import "lib.typ": *

#let blue = rgb("1F5FBF")
#let red = rgb("C62828")
#let green = rgb("1E8449")

// HTML has no drawings: there they are SVG pictures
#let drawing(body) = context if target() == "html" { html.frame(body) } else { body }

// ---- The positions of the watch ----

// One position: DU and DD seen from above, the others from the front
#let position(code) = drawing(box(width: 20mm, height: 20mm, {
  let c = 10mm
  let angle = (DU: 0deg, DD: 180deg, CU: -90deg, CD: 90deg, CL: 180deg, CR: 0deg).at(code)
  let back = code == "DD"
  place(rotate(angle, origin: center, box(width: 20mm, height: 20mm, {
    // The crown, at 3 o'clock
    place(dx: c + 7.2mm, dy: c - 1.1mm, rect(width: 2mm, height: 2.2mm, radius: 0.4mm, fill: orange.darken(35%), stroke: 0.5pt + ink))
    place(dx: c - 7.5mm, dy: c - 7.5mm, circle(radius: 7.5mm, fill: if back { luma(215) } else { white }, stroke: 1.2pt + navy))
    if back {
      place(dx: c - 5.2mm, dy: c - 5.2mm, circle(radius: 5.2mm, stroke: 0.6pt + luma(110)))
      for i in range(6) {
        place(dx: c + 6.35mm * calc.cos(i * 60deg) - 0.5mm, dy: c + 6.35mm * calc.sin(i * 60deg) - 0.5mm,
          circle(radius: 0.5mm, fill: luma(110)))
      }
    } else {
      for i in range(12) {
        let long = if i == 9 { 2.2mm } else { 1mm } // 12 o'clock
        let (x, y) = (calc.cos(i * 30deg), calc.sin(i * 30deg))
        place(line(start: (c + 6.6mm * x, c + 6.6mm * y), end: (c + (6.6mm - long) * x, c + (6.6mm - long) * y),
          stroke: (if i == 9 { 1.6pt } else { 0.7pt }) + navy))
      }
      // Ten past ten
      place(line(start: (c, c), end: (c - 2.7mm, c - 1.7mm), stroke: (paint: ink, thickness: 1.3pt, cap: "round")))
      place(line(start: (c, c), end: (c + 4mm, c - 2.4mm), stroke: (paint: ink, thickness: 0.9pt, cap: "round")))
      place(dx: c - 0.5mm, dy: c - 0.5mm, circle(radius: 0.5mm, fill: ink))
    }
  })))
}))

// ---- The sound of the beats ----

#let sound-texts = (
  en: (
    tic: "Tic", toc: "Toc", next: "Next tic", lift: "lift time",
    pulses: ("Unlocking", "Impulse", "Locking and banking"),
    period: [Period T: from tic to tic],
    rate: ([Rate], [The period T compared with the nominal one of the beat rate.]),
    be: ([Beat error], [Half the difference between the two intervals, always positive:]),
    amp: ([Amplitude], [From the lift time, the period and the lift angle. A shorter lift time means a higher amplitude.]),
  ),
  es: (
    tic: "Tic", toc: "Toc", next: "Tic siguiente", lift: "tiempo de alzamiento",
    pulses: ("Desbloqueo", "Impulso", "Bloqueo y tope"),
    period: [Período T: de tic a tic],
    rate: ([Marcha], [El período T comparado con el nominal de la frecuencia de batido.]),
    be: ([Error de batido], [La mitad de la diferencia entre los dos intervalos, siempre positiva:]),
    amp: ([Amplitud], [A partir del tiempo de alzamiento, el período y el ángulo de alzamiento. Un tiempo más corto indica una amplitud mayor.]),
  ),
  de: (
    tic: "Tick", toc: "Tack", next: "Nächster Tick", lift: "Hebungszeit",
    pulses: ("Auslösung", "Impuls", "Sperrung und Anschlag"),
    period: [Periode T: von Tick zu Tick],
    rate: ([Gangabweichung], [Die Periode T im Vergleich zur Nennperiode der Schlagzahl.]),
    be: ([Abfallfehler], [Die Hälfte der Differenz zwischen den beiden Intervallen, immer positiv:]),
    amp: ([Amplitude], [Aus Hebungszeit, Periode und Hebungswinkel. Eine kürzere Hebungszeit bedeutet eine größere Amplitude.]),
  ),
)

// The three pulses of a beat: where they start, and their height (mm)
#let pulses = ((0, 10), (15, 4.5), (30, 15))
#let peak = 0.5 // from the start of a pulse to its highest point

// A line along y0 with a beat at each of the starts, all in mm
#let trace(width, y0, starts, scale: 1) = {
  let points = ((0, 0),)
  for s in starts {
    for (dx, h) in pulses {
      let x0 = s + dx * scale
      points.push((x0, 0))
      for i in range(1, 100) {
        let u = i * 0.1
        points.push((x0 + u, h * calc.exp(-u / 2.4) * calc.sin(u / 2 * 360deg) * 1.23))
      }
    }
  }
  points.push((width, 0))
  let points = points.filter(p => p.at(0) <= width)
  place(curve(stroke: (paint: ink, thickness: 0.9pt, join: "round"),
    curve.move((0mm, y0 * 1mm)),
    ..points.map(((x, y)) => curve.line((x * 1mm, (y0 - y) * 1mm)))))
}

#let dashed(x, y1, y2, paint) = place(line(start: (x * 1mm, y1 * 1mm), end: (x * 1mm, y2 * 1mm),
  stroke: (paint: paint, thickness: 0.7pt, dash: "dashed")))

// Centered on x
#let label-at(x, y, body, width: 50) = place(dx: (x - width / 2) * 1mm, dy: y * 1mm,
  box(width: width * 1mm, align(center, { set par(leading: 0.5em); body })))

#let arrow(x1, x2, y, paint) = {
  place(line(start: (x1 * 1mm, y * 1mm), end: (x2 * 1mm, y * 1mm), stroke: 0.9pt + paint))
  for (x, d) in ((x1, 1), (x2, -1)) {
    place(polygon(fill: paint, (x * 1mm, y * 1mm), ((x + d * 2) * 1mm, (y - 0.9) * 1mm), ((x + d * 2) * 1mm, (y + 0.9) * 1mm)))
  }
}

#let number(n, paint) = box(baseline: 25%, circle(radius: 2.1mm, fill: paint, inset: 0pt,
  align(center + horizon, text(size: 7.5pt, weight: "bold", fill: white, str(n)))))

// The three pulses of one beat, with their names
#let pulses-diagram(caption) = figure(caption: caption, drawing(context {
  let t = sound-texts.at(text.lang)
  let scale = 1.9
  box(width: 100mm, height: 54mm, fill: rgb("F5F8F9"), radius: 2mm, clip: true, {
    trace(100, 38, (14,), scale: scale)
    for (i, paint) in (blue, green, red).enumerate() {
      let x = 14 + pulses.at(i).at(0) * scale + peak
      dashed(x, 16.5, 38 - pulses.at(i).at(1) - 1, paint)
      label-at(x, 2.5, width: 27, text(size: 8pt, fill: paint, weight: "bold")[#number(i + 1, paint) \ #t.pulses.at(i)])
    }
  })
}))

// Two beats and the next one, with what is measured on them
#let sound-diagram(caption) = figure(caption: caption, drawing(context {
  let t = sound-texts.at(text.lang)
  set text(size: 8pt)
  let (tic, toc, next) = (6, 74, 132)
  let y0 = 39
  let lift = pulses.at(2).at(0)
  box(width: 174mm, {
    box(width: 174mm, height: 82mm, {
      for (x, w, paint, name) in ((tic, 46, blue, t.tic), (toc, 46, red, t.toc), (next, 46, blue, t.next)) {
        place(dx: (x - 5) * 1mm, dy: 7mm, rect(width: w * 1mm, height: 47mm, radius: 2mm, fill: paint.lighten(92%)))
        label-at(x - 5 + w / 2, 1, width: w, text(size: 11pt, weight: "bold", fill: paint, name))
      }
      trace(174, y0, (tic, toc, next))
      for (x, paint) in ((tic, blue), (toc, red)) {
        dashed(x + peak, 14, if x == tic { 76 } else { 64 }, paint)
        dashed(x + lift + peak, 14, y0 - 16, paint)
        arrow(x + peak, x + lift + peak, 15, paint)
        label-at(x + lift / 2 + peak, 9.5, width: 44, text(fill: paint, weight: "bold", t.lift))
        for (i, p) in (blue, green, red).enumerate() {
          label-at(x + pulses.at(i).at(0) + peak + (if i == 2 { 4.5 } else { 3.5 }), 18.5, width: 8, number(i + 1, p))
        }
      }
      dashed(next + peak, 14, 76, blue)
      arrow(tic + peak, toc + peak, 60, blue)
      label-at((tic + toc) / 2, 61.5, text(size: 9pt, fill: blue)[$t_1$])
      arrow(toc + peak, next + peak, 60, red)
      label-at((toc + next) / 2, 61.5, text(size: 9pt, fill: red)[$t_2$])
      arrow(tic + peak, next + peak, 72, ink)
      label-at((tic + next) / 2, 74, width: 100, strong(t.period))
    })
    align(center, range(3).map(i => [#number(i + 1, (blue, green, red).at(i)) #t.pulses.at(i)]).join(h(8mm)))
    v(1mm)
    set par(leading: 0.65em, spacing: 0.9em)
    set align(left)
    grid(columns: (1fr, 1fr, 1fr), gutter: 3mm,
      ..((t.rate, navy, none), (t.be, navy, $ "B.E." = abs(t_1 - t_2) / 2 $), (t.amp, navy, none)).map(((b, paint, formula)) =>
        grid.cell(fill: pale, inset: 3mm)[
          #text(size: 9.5pt, weight: "bold", fill: paint, b.at(0))

          #b.at(1)
          #formula
        ]))
  })
}))
