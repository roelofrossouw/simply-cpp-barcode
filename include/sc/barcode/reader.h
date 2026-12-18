#ifndef SC_BARCODE_READER_H
#define SC_BARCODE_READER_H
// sc::barcode::reader, every common barcode read from a picture: QR codes, Data Matrix, Aztec, PDF417
// and the linear (1D) codes; part of barcode.h.
//
//     const sc::barcode::reader qr{{sc::barcode::format::qr_code}};
//     for (const auto &code: qr.read("disc.jpg"))
//         std::cout << sc::barcode::name(code.format) << " at " << code.corners.bounds() << ": " << code.text << "\n";
//
// Codes are found turned any way (the corners follow them), small (enlarged to find them), on light or
// dark and in noisy scans. PDF417s too poor for this (a 200 dpi scan of a card) are sc::barcode::pdf417's.

#include <sc/barcode/barcode.h>
#include <sc/geometry/point.h>

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sc::barcode {
    // A barcode's symbology. Variants are given as their symbology: a QR Code Model 1 as qr_code,
    // Code 39 Extended as code_39, ITF-14 as itf, ISBN as ean_13, DataBar Stacked as databar,
    // Compact PDF417 as pdf417. other: one this list doesn't name (only ever found, never asked for).
    enum class format : std::uint8_t {
        // matrix (2D)
        qr_code, micro_qr_code, rmqr_code, data_matrix, aztec, pdf417, maxicode,
        // linear (1D)
        code_39, code_93, code_128, codabar, itf, ean_8, ean_13, upc_a, upc_e, databar, databar_expanded, databar_limited,
        other
    };

    // Its usual name: "QR Code", "Data Matrix", "EAN-13", "Code 128" ...
    [[nodiscard]] std::string_view name(format which);
    // The format a name means, in any case, with or without spaces, '-' and '_': "QR Code", "qrcode",
    // "qr_code", "EAN-13", "ean13". nullopt: no format of that name ("other" isn't one).
    [[nodiscard]] std::optional<format> format_named(std::string_view name);
    // QR codes, Data Matrix, Aztec, PDF417 and MaxiCode; not the linear ones (nor other).
    [[nodiscard]] bool matrix(format which);

    // A set of formats.
    class formats {
    public:
        // None.
        constexpr formats() = default;
        constexpr formats(std::initializer_list<format> list) {
            for (const auto one: list) bits_ |= bit(one);
        }

        // Every format; the matrix (2D) ones; the linear (1D) ones.
        [[nodiscard]] static formats all();
        [[nodiscard]] static formats matrix();
        [[nodiscard]] static formats linear();

        [[nodiscard]] constexpr bool contains(const format which) const { return (bits_ & bit(which)) != 0; }
        [[nodiscard]] constexpr bool empty() const { return bits_ == 0; }
        // In the enum's order.
        [[nodiscard]] std::vector<format> list() const;

        constexpr formats operator|(const formats &other) const { return from_bits(bits_ | other.bits_); }
        constexpr formats operator|(const format which) const { return from_bits(bits_ | bit(which)); }
        constexpr bool operator==(const formats &) const = default;

    private:
        static constexpr std::uint32_t bit(const format which) { return std::uint32_t{1} << static_cast<unsigned>(which); }
        static constexpr formats from_bits(const std::uint32_t bits) {
            formats out;
            out.bits_ = bits;
            return out;
        }

        std::uint32_t bits_ = 0;
    };

    // Where a barcode lies in the picture (its pixels, from the top left): its own four corners,
    // turned with it, so a code upside down has its top_left at the bottom right of the picture. A
    // linear code's are the ends of the line it was read along (a thin box).
    struct corners {
        sc::point top_left, top_right, bottom_right, bottom_left;

        // The upright rectangle around them, in whole pixels.
        [[nodiscard]] sc::rect_i bounds() const;
        [[nodiscard]] sc::point centre() const;
        // How far the code is turned, clockwise in the picture: -180 to 180 degrees, 0 upright.
        [[nodiscard]] double rotation_degrees() const;
    };

    // A barcode read: its format, what it holds and where it is.
    struct symbol {
        barcode::format format = barcode::format::other;
        // What it holds as text, UTF-8: decoded from the code's character set (its ECI, else the
        // one it most likely is), line breaks and other control characters as they are (GS1 data
        // with its GS separators).
        std::string text;
        // What it holds, the bytes as encoded (for binary data).
        std::string bytes;
        barcode::corners corners;
    };

    // A picture's file in memory (PNG, JPEG, WebP, TIFF, BMP ...: what OpenCV reads), not owned:
    // sc::qrencode::code::png(), a download, sc::image::picture::encoded().
    struct encoded {
        std::string_view bytes;
    };

    // The barcodes of some formats in a picture. A reader holds only its formats: read() may be
    // called from several threads at once.
    class reader {
    public:
        // Every format.
        reader();
        // These only (fewer is faster, and no false finds among the others). Throws
        // std::invalid_argument for none.
        explicit reader(formats which);

        // The barcodes in picture, decoded, top to bottom (by their bounds), each once. Throws
        // std::invalid_argument for an empty picture or a stride shorter than its width.
        [[nodiscard]] std::vector<symbol> read(const grey_view &picture) const;
        // The same from a picture's file, colour or grey. Throws std::runtime_error when it can't
        // be read.
        [[nodiscard]] std::vector<symbol> read(const std::filesystem::path &file) const;
        // The same from a picture's file in memory. Throws std::runtime_error when it can't be
        // decoded.
        [[nodiscard]] std::vector<symbol> read(const encoded &picture) const;

        [[nodiscard]] const formats &which() const { return which_; }

    private:
        formats which_;
    };
}

#endif
