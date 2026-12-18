#ifndef SC_BARCODE_H
#define SC_BARCODE_H
// Barcodes read from pictures, by reader classes (their own headers, all included here) over the
// same picture type (here). zxing-cpp (Apache-2.0) does the decoding and OpenCV the image work;
// neither shows here. (Making QR codes is sc-qrencode's: small, with no image library.)
//
//   sc::barcode::reader  every common format: QR codes (also Micro QR and rMQR), Data Matrix, Aztec,
//                        PDF417, MaxiCode, and the linear ones (Code 39/93/128, Codabar, ITF, EAN/UPC,
//                        DataBar), turned any way, small, inverted or noisy; each with its format,
//                        text, bytes and four corners (reader.h).
//   sc::barcode::pdf417  PDF417 (ISO/IEC 15438), also from poor scans: a barcode with too few pixels
//                        to a module for a decoder as it is (a 200 dpi scan of a card: about 1.4) is
//                        tried again, in its own band of the picture, enlarged and thresholded
//                        locally, with the settings that read such scans first, each in a thread of
//                        its own, until it decodes, its tries run out or the time is up.
//
// pdf417 returns a barcode found but not decoded too, with no bytes, so the caller knows one is there.
//
//     for (const auto &code: sc::barcode::reader{{sc::barcode::format::qr_code}}.read("invoice.png"))
//         use(code.text);                         // and code.corners: where it lies, turned with it
//     const sc::barcode::grey_view picture{pixels, {width, height}};
//     for (const auto &code: sc::barcode::pdf417{}.read(picture))
//         if (code.decoded()) use(code.bytes);  // the barcode's bytes, as they were encoded

#include <sc/geometry/rect.h>
#include <sc/geometry/size.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sc::barcode {
    // A grey picture in memory: 8-bit, one channel, rows stride bytes apart (0: the width), not
    // owned (it must outlive read()).
    struct grey_view {
        const std::uint8_t *pixels = nullptr;
        sc::size_i size;
        std::ptrdiff_t stride = 0;
    };

    // A PDF417 found (sc::barcode::pdf417): where (in the picture's pixels), its bytes (empty when it couldn't be decoded),
    // the decoding attempts it took or used up (1: at once), and the enlargement it decoded at.
    struct code {
        sc::rect_i where;
        std::string bytes;
        int tries = 0;
        double scale = 1;
        [[nodiscard]] bool decoded() const { return !bytes.empty(); }
    };

    // How hard a reader tries.
    struct effort {
        // Attempts for each barcode that doesn't decode at once (each tries one enlargement and
        // threshold: about 4 ms on a card's band).
        int max_tries = 1500;
        // When to stop trying, from the start of read().
        std::chrono::steady_clock::duration time_limit = std::chrono::seconds{30};
        // A barcode whose long side is shorter than this (pixels) isn't returned: one of about 400
        // modules across (a card's PDF417) can't be decoded below it however hard it's tried, and is
        // likely not a barcode at all. 0: every one found.
        int smallest = 250;
    };
}

// The readers, one header each
#include <sc/barcode/pdf417.h>
#include <sc/barcode/reader.h>

#endif
