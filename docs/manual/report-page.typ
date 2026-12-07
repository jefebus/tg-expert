// The top of the first page of the report that tests/manual_shots.c saves, as a
// picture for the manual. Used by make screenshots, next to pdf-export.pdf.

#set page(width: 210mm, height: 180mm, margin: 0pt)
#box(width: 210mm, height: 180mm, clip: true, image("pdf-export.pdf", page: 1, width: 210mm))
