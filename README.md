# simply-cpp-barcode

Barcodes for simply-cpp, read from pictures: QR codes, Data Matrix, Aztec, PDF417, MaxiCode and the
linear codes, by reader classes over the same picture type. [zxing-cpp](https://github.com/zxing-cpp/zxing-cpp)
does the decoding and OpenCV the image work; neither shows in the API. Making QR codes is [sc-qrencode](https://github.com/roelofrossouw/simply-cpp-qrencode)'s,
which stays small (no image library).

| Reader | Reads |
|---|---|
| `sc::barcode::reader` | every common format, or the ones asked for: QR Code, Micro QR, rMQR, Data Matrix, Aztec, PDF417, MaxiCode, Code 39/93/128, Codabar, ITF, EAN-8/13, UPC-A/E, DataBar (Expanded, Limited); turned any way, small, inverted, noisy |
| `sc::barcode::pdf417` | PDF417 (ISO/IEC 15438), also from poor scans (a 200 dpi scan of a card) |

```cpp
#include <sc/barcode/barcode.h>

using sc::barcode::format;
const sc::barcode::reader qr{{format::qr_code, format::data_matrix}};   // or sc::barcode::reader{}: every format
for (const auto &code: qr.read("disc.jpg")) {                           // a file, encoded{png}, or grey_view
    std::cout << sc::barcode::name(code.format) << ": " << code.text << "\n";   // "QR Code: https://example.com/..."
    const auto where = code.corners.bounds();                              // sc::rect_i; corners turn with the code
    const double turned = code.corners.rotation_degrees();                 // clockwise, -180 to 180
}

const sc::barcode::grey_view picture{pixels, {width, height}, stride};   // 8-bit grey, not owned
const sc::barcode::pdf417 reader{{.max_tries = 1500, .time_limit = std::chrono::seconds{20}}};
for (const auto &code: reader.read(picture)) {
    if (code.decoded()) use(code.bytes);                // the bytes as encoded
    else std::cerr << "a barcode at " << code.where.left() << "," << code.where.top() << " that didn't decode\n";
}
```

## Every format: sc::barcode::reader

- **Formats**: `sc::barcode::format`, an enum of the symbologies (variants come as their symbology:
  ISBN as `ean_13`, ITF-14 as `itf`, Compact PDF417 as `pdf417`; `other` for one the enum doesn't
  name). `sc::barcode::formats` is a set of them (`{format::qr_code, format::aztec}`,
  `formats::all()`, `matrix()`, `linear()`, joined with `|`); a reader reads only its set, which is
  faster and finds nothing false among the others. `name(format)` gives "QR Code", "EAN-13", ...;
  `format_named("qr-code")` the other way (any case, spaces, `-` and `_` optional).
- **Pictures**: a `grey_view` in memory, a file (`std::filesystem::path`), or a picture's file in
  memory (`sc::barcode::encoded{bytes}`: PNG, JPEG, WebP, ... as OpenCV reads them; so also
  sc-qrencode's `png()` and sc-image's `picture::encoded()`). Colour is greyed.
- **Each code found** (`sc::barcode::symbol`, top to bottom by its bounds, each once): its `format`,
  `text` (UTF-8, from its character set; line breaks as they are), `bytes` (as encoded, for binary
  data) and `corners`: its own top left, top right, bottom right and bottom left in the picture's
  pixels, turned with it, with `bounds()`, `centre()` and `rotation_degrees()`.
- **Hard pictures**: matrix codes are read turned any way, linear codes a quarter turn either way or
  upside down too; light on dark; noisy, blurred and JPEG-compressed. Pictures up to 6 million pixels
  are also read enlarged twice, which finds codes with as little as about 1.1 pixels to a module
  (a QR code's) that don't read as they are. Only codes that decode are returned.
- PDF417s too poor for this (a card's at 200 dpi) are `sc::barcode::pdf417`'s, below.

A reader holds only its formats, so `read()` may be called from several threads at once.

## PDF417

- **Finds** every PDF417 in the picture, as it is and enlarged twice and thresholded (which finds small
  ones), and returns them top to bottom (`sc::barcode::code`): where (`sc::rect_i`, the picture's
  pixels), the bytes, the tries it took and the enlargement it decoded at.
- **Decodes poor scans.** A barcode with too few pixels to a module for a decoder as it is (a 200 dpi
  scan of a card has about 1.4) is tried again in its own band of the picture (a tight crop decodes
  worse), enlarged 3.4 to 4.6 times with Lanczos or cubic interpolation and thresholded locally
  (Gaussian or mean, several block sizes and offsets), the settings that read such scans first. Each
  such barcode is tried in a thread of its own, up to `max_tries` (1500, about 4 ms each on a card's
  band) or until `time_limit` (30 s): the reader's `sc::barcode::effort`.
- **Found but not decoded** is still returned, with no bytes (`decoded()` false), so the caller knows a
  barcode is there.
- **Small ones are left out**: a barcode whose long side is under `smallest` pixels (250: a card's,
  about 400 modules across, can't be decoded below it). 0 returns every one found.

For a card, scan at 400 dpi or more (300 at least) or photograph it at least about 1500 pixels wide:
then it decodes at once. A reader holds only its effort, so `read()` may be called from several
threads at once.

## Building and testing

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

It needs sc-core, zxing-cpp (`libzxing-dev`; Homebrew `zxing-cpp`) and OpenCV (`libopencv-dev`;
Homebrew `opencv`), found or installed by CMake. The test makes barcodes with zxing-cpp's writer where
it has one (Homebrew's; Ubuntu's zxing-cpp is built without it, so there the same barcodes come from
`tests/data`, rewritten by `SC_BARCODE_WRITE_FIXTURES=1`) and reads them sharp, as a 200 dpi scan,
blurred past a first reading, two in one picture, too small, and with the tries used up. The reader's
test makes QR codes with [sc-qrencode](https://github.com/roelofrossouw/simply-cpp-qrencode) (a test
dependency only, found or installed by CMake) and reads them sharp, turned 30, 45, 90, 180 and -60
degrees, at 1.1 pixels to a module, small and turned (a licence disc's on a 200 dpi scan), noisy
(grain, blur, JPEG at quality 30), light on dark, over lines (a vCard), accented, binary, and two
among text on a 200 dpi page; and Data Matrix, Aztec, PDF417, Code 128 and EAN-13 samples (zxing-cpp's
writer, else `tests/data/format-*.png`), also turned. It passes with zxing-cpp 2.3 (Ubuntu resolute)
and 3.2 (Homebrew).

`sc-barcode-read [--format NAME]... PICTURE...` prints the barcodes in pictures: each one's format,
where it is, how far it's turned, and its text. `sc-barcode-demo PICTURE` does the same with the
PDF417 reader for poor scans.

## License

Apache License 2.0 (see `LICENSE` and `NOTICE`). zxing-cpp and OpenCV are Apache-2.0 too.
