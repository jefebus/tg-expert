// Shared helpers for the tg-expert manual, in every language.
// Paths in these functions (images/) are relative to this file.
// The look follows the web pages (pages/index.html): dark band, trace, accents.

#let version = sys.inputs.at("version", default: read("../../version").trim())

#let night = rgb("080d14") // background of the web pages
#let navy = rgb("0B1622") // ink of headings, tables and controls
#let teal = rgb("1F78D6") // blue accent
#let accents = (teal, rgb("D4359F"), rgb("8A4FE0")) // blue, pink, purple
#let pale = rgb("EEF5FC")
#let orange = rgb("FFF3D8")
#let ink = rgb("243746")
#let muted = rgb("5A6B7E")
#let grid-color = rgb("D6DEE7")
#let sans = "Inter"
// No monospace font: labels and numbers use Inter with tabular digits (tnum).
// To bundle an OFL mono font later, add it to fonts/ and set font: in the
// text() calls that have features: ("tnum",).

// Small capitals label, as the eyebrows of the web pages
#let mono(size: 7.5pt, fill: teal, body) = text(
  features: ("tnum",), size: size, fill: fill, weight: "bold", tracking: 0.14em, upper(body))

#let eyebrow(body, fill: teal) = [
  #box(line(length: 9mm, stroke: 1.2pt + fill)) #h(2.5mm) #box(baseline: -0.5pt, mono(fill: fill, body))
]

#let cover-texts = (
  en: (
    eyebrow: "Open-source timegrapher",
    contents: "Contents",
  ),
  es: (
    eyebrow: "Cronocomparador de código abierto",
    contents: "Índice",
  ),
  de: (
    eyebrow: "Quelloffene Zeitwaage",
    contents: "Inhalt",
  ),
)

// Front page: the trace on timegrapher paper, the title below
#let cover(lang, title, subtitle) = {
  let t = cover-texts.at(lang, default: cover-texts.en)
  set par(spacing: 0pt)
  set block(spacing: 0pt)
  // graph paper, 1 mm and 5 mm
  place(rect(width: 100%, height: 100%, stroke: none, fill: tiling(size: (1mm, 1mm),
    place(rect(width: 1mm, height: 1mm, stroke: 0.12pt + rgb("DFE8F0"))))))
  place(rect(width: 100%, height: 100%, stroke: none, fill: tiling(size: (5mm, 5mm),
    place(rect(width: 5mm, height: 5mm, stroke: 0.3pt + rgb("C9D7E4"))))))
  place(top + left, dy: 62mm, image("images/cover-trace.svg", width: 100%, height: 70mm, fit: "stretch"))
  pad(x: 20mm, top: 18mm, grid(columns: (auto, 1fr, auto), align: horizon, column-gutter: 4mm,
    image("images/cover-logo.svg", width: 12mm),
    text(size: 14pt, fill: muted)[tg-#text(weight: "bold", fill: navy)[expert]],
    mono(fill: muted)[v#version],
  ))
  place(bottom + left, dx: 20mm, dy: -22mm, block(width: 170mm)[
    #eyebrow(t.eyebrow)
    #v(11mm)
    #text(size: 54pt, weight: "bold", fill: navy, tracking: -0.05em, par(leading: 0.18em, title))
    #v(12mm)
    #block(width: 125mm, text(size: 12.5pt, fill: muted, subtitle))
    #v(9mm)
    #grid(columns: (1fr, auto), align: bottom,
      stack(dir: ltr, spacing: 1.5mm, ..accents.map(c => box(width: 10mm, height: 1mm, radius: 1mm, fill: c))),
      mono(size: 6.5pt, fill: muted)[Linux · Windows · macOS],
    )
  ])
}

// "01" for a chapter, "A" for an appendix
#let chapter-label(numbering-pattern, n) = {
  let label = numbering(numbering-pattern, n)
  if n < 10 and label.match(regex("^\d+$")) != none { "0" + label } else { label }
}

// Table of contents: chapters with their number in an accent colour
#let contents(lang, title) = {
  let t = cover-texts.at(lang, default: cover-texts.en)
  show link: it => it.body
  show outline.entry.where(level: 1): it => {
    let n = counter(heading).at(it.element.location()).first()
    v(5mm, weak: true)
    link(it.element.location(), grid(columns: (11mm, 1fr, auto), align: bottom,
      text(features: ("tnum",), size: 8.5pt, weight: "bold", fill: accents.at(calc.rem(n - 1, 3)),
        chapter-label(it.element.numbering, n)),
      text(size: 11pt, weight: "bold", fill: navy, it.body()),
      text(features: ("tnum",), size: 8.5pt, fill: navy, it.page()),
    ))
    v(1.5mm)
    line(length: 100%, stroke: 0.5pt + grid-color)
    v(0.5mm)
  }
  show outline.entry.where(level: 2): it => {
    v(2.2mm, weak: true)
    link(it.element.location(), grid(columns: (11mm, 1fr, auto), align: bottom,
      [],
      text(size: 9pt, fill: ink, it.body()),
      text(features: ("tnum",), size: 7.5pt, fill: muted, it.page()),
    ))
  }
  eyebrow[tg-expert · #title]
  v(5mm)
  text(size: 28pt, weight: "bold", fill: navy, tracking: -0.04em, t.contents)
  v(6mm)
  outline(title: none, depth: 2)
}

#let manual(lang: "en", title: "User Manual", subtitle: "", edition: "", body) = {
  set document(title: "tg-expert " + version + " " + title, author: "jefebus")
  set page(
    paper: "a4",
    margin: (x: 18mm, y: 17mm),
    footer: context [
      #line(length: 100%, stroke: 0.5pt + grid-color)
      #v(3pt)
      #text(size: 8pt, fill: muted)[tg-expert #version · #title]
      #h(1fr)
      #text(features: ("tnum",), size: 7.5pt, fill: muted)[#counter(page).display("1")]
    ],
  )
  set text(font: sans, size: 9.5pt, fill: ink, lang: lang)
  set par(
    leading: 1.0em,
    spacing: 1.7em, // more than the leading, so that paragraphs stand apart
    justify: false,
  )
  set heading(numbering: "1.1")

  // Keep the original heading element, numbering, labels and outline entries.
  // In HTML, the headings stay as they are.
  show heading.where(level: 1): it => context {
    if target() == "html" { return it }
    pagebreak(weak: true)
    let n = counter(heading).get().first()
    block(below: 1.6em, sticky: true)[
      #mono(fill: accents.at(calc.rem(n - 1, 3)))[#chapter-label(it.numbering, n) /]
      #v(4mm)
      #text(size: 22pt, weight: "bold", fill: navy, tracking: -0.03em, it.body)
      #v(3mm)
      #line(length: 100%, stroke: 0.6pt + grid-color)
    ]
  }
  show heading.where(level: 2): set text(size: 12pt, weight: "bold", fill: navy, tracking: -0.01em)
  show heading.where(level: 2): set block(above: 2em, below: 1em, sticky: true)
  show heading.where(level: 3): set text(size: 10pt, weight: "bold", fill: navy)
  show heading.where(level: 3): set block(above: 1.8em, below: 1em, sticky: true)
  show heading.where(level: 2): it => context {
    if target() == "html" { return it }
    block[
      #text(features: ("tnum",), size: 9pt, fill: muted, counter(heading).display())
      #h(3mm)
      #it.body
    ]
  }
  show link: underline

  set table(
    inset: 5pt,
    stroke: 0.35pt + grid-color,
    fill: (x, y) => if y == 0 { navy }
      else if calc.rem(y, 2) == 0 { rgb("F5F8FB") }
      else { white },
  )
  show table.cell.where(y: 0): set text(fill: white, weight: "bold")
  set figure(gap: 5pt)
  show figure.caption: set text(size: 8pt, fill: muted)
  show figure: set block(below: 1.8em)

  context {
    if target() == "html" {
      // A column about as wide as the text of the A4 page, so that a picture given as a
      // part of the width has the same size as in the PDF, and not of the whole window
      html.elem("style", "
        body { max-width: 46rem; margin: 2rem auto; padding: 0 1.25rem;
          font-family: Inter, system-ui, sans-serif; line-height: 1.55; color: #243746; }
        h1, h2, h3, h4 { color: #0b1622; line-height: 1.25; }
        h2 { margin-top: 3rem; padding-bottom: 0.4rem; border-bottom: 1px solid #d6dee7; }
        a { color: #1f78d6; }
        code { font-size: 0.9em; }
        table { border-collapse: collapse; }
        th, td { padding: 0.3rem 0.6rem; border: 1px solid #d6dee7; vertical-align: top; }
        th { background: #0b1622; color: white; text-align: left; }
        figure { margin: 1.5rem 0; }
        figure img, figure svg { max-width: 100%; height: auto !important; margin: 0 auto; }
        figcaption { font-size: 0.85rem; color: #5a6b7e; text-align: center; margin-top: 0.4rem; }
      ")
      align(center)[
        #text(size: 28pt, weight: "bold", fill: navy)[tg-expert]
        #v(0.3em)
        #text(size: 16pt, fill: navy)[#title]
        #v(0.5em)
        #text(size: 11pt, fill: muted, subtitle)
        #v(1.5em)
        #text(size: 9pt, fill: teal)[#edition #version]
      ]
    }
  }
  context if target() != "html" {
    page(margin: 0pt, footer: none, cover(lang, title, subtitle))
  }
  context if target() != "html" { contents(lang, title) } else { outline(depth: 2) }
  body
}

// Existing placeholder helper; production images still use shot().
#let screenshot(file, caption) = figure(
  rect(width: 100%, height: 5cm, stroke: (dash: "dashed", paint: teal), inset: 8pt)[
    #set align(center + horizon)
    #text(fill: teal, weight: "bold")[SCREENSHOT NEEDED] \
    #text(fill: teal)[images/#file] \
    #text(size: 9pt)[#caption]
  ],
  caption: caption,
)

// A screenshot in the language of the document: images/ in English, images/es
// and images/de. A shared picture is the same in every language, in images/.
// tests/manual_shots.c makes all but the photo.
#let shot(file, caption, width: 100%, shared: false) = context {
  let folder = if shared or text.lang == "en" { "images/" } else { "images/" + text.lang + "/" }
  let img = image(folder + file, width: width)
  figure(
    if target() == "html" { img }
    else { box(stroke: 0.5pt + grid-color, img) },
    caption: caption,
  )
}

// The state of the clock icon: no-input, no-beat, other-beat or ok
#let clock-icon(name) = box(baseline: 38%, image("images/icon-" + name + ".png", width: 3.84em, height: 2.4em))

// Paperstrips side by side, each with its label
#let strips(caption, ..labels) = figure(
  table(
    columns: (1fr,) * labels.named().len(),
    stroke: none, fill: none, inset: 2pt, align: center + top,
    ..labels.named().keys().map(name => image("images/strip-" + name + ".png", width: 100%)),
    ..labels.named().values().map(label => text(size: 8pt, label)),
  ),
  kind: image,
  caption: caption,
)

#let ui(body) = text(weight: "bold", fill: navy, body)

// Existing translated labels, unchanged from the original shared library.
// Note box: optional background and label in the document language.
#let note(body, color: pale) = {
  let labels = (
    en: "Note.",
    es: "Nota.",
    de: "Hinweis.",
  )

  // A bar on the left, blue, or amber for a warning on orange
  let bar = if color == orange { rgb("E0A100") } else { teal }
  block(
    fill: color,
    stroke: (left: 2.5pt + bar),
    inset: (x: 10pt, y: 8pt),
    width: 100%,
  )[
    #context strong(labels.at(text.lang, default: "Note."))
    #body
  ]
}
