# VLS Custom Fonts

## Bitmap fonts (.vlsfont)

Bitmap font assets use the `.vlsfont` format: 95 printable ASCII characters (code points 32 through 126), in ascending character order.

Each character occupies one line containing 14 hexadecimal digits: seven 5-bit rows, two hex digits per row. Only values 00 through 1F are valid. Whitespace and line breaks are ignored by the loader.

Install a bitmap font as:

`VehicleLEDSystem/fonts/<font-name>.vlsfont`

Select Running Text, choose **Custom Bitmap**, and enter the filename without the extension. Font names may contain letters, digits, underscore, and hyphen.

## TrueType fonts (.ttf)

VLS also supports TrueType font files. Copy a `.ttf` file into:

`VehicleLEDSystem/fonts/<font-name>.ttf`

In the Running Text font selector choose **TrueType (.ttf)** and enter the filename without the extension. The renderer rasterizes printable ASCII glyphs into a compact 10×14 LED glyph cache; the font is loaded once and is not decoded for every LED pixel. TTF files are limited to 2 MiB. If a selected TTF is missing or invalid, VLS falls back to its built-in bitmap font.

Use fonts whose licenses permit redistribution/use in mods. The user is responsible for the font file they install.

`default.vlsfont` is the included starter bitmap font.
