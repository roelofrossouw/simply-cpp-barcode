#include <sc/barcode/reader.h>

#include <ZXing/ReadBarcode.h>
#include <ZXing/Version.h>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace sc::barcode {
    namespace {
        using zf = ZXing::BarcodeFormat;

        constexpr std::array all_formats{
            format::qr_code, format::micro_qr_code, format::rmqr_code, format::data_matrix, format::aztec, format::pdf417, format::maxicode,
            format::code_39, format::code_93, format::code_128, format::codabar, format::itf, format::ean_8, format::ean_13, format::upc_a,
            format::upc_e, format::databar, format::databar_expanded, format::databar_limited};

        // zxing-cpp's name for each of ours (2.x has flags, 3.x symbologies and their variants; asking
        // for a symbology finds its variants).
        zf zxing_format(const format which) {
            switch (which) {
                case format::qr_code: return zf::QRCode;
                case format::micro_qr_code: return zf::MicroQRCode;
                case format::rmqr_code: return zf::RMQRCode;
                case format::data_matrix: return zf::DataMatrix;
                case format::aztec: return zf::Aztec;
                case format::pdf417: return zf::PDF417;
                case format::maxicode: return zf::MaxiCode;
                case format::code_39: return zf::Code39;
                case format::code_93: return zf::Code93;
                case format::code_128: return zf::Code128;
                case format::codabar: return zf::Codabar;
                case format::itf: return zf::ITF;
                case format::ean_8: return zf::EAN8;
                case format::ean_13: return zf::EAN13;
                case format::upc_a: return zf::UPCA;
                case format::upc_e: return zf::UPCE;
                case format::databar: return zf::DataBar;
#if ZXING_VERSION_MAJOR >= 3
                case format::databar_expanded: return zf::DataBarExp;
                case format::databar_limited: return zf::DataBarLtd;
#else
                case format::databar_expanded: return zf::DataBarExpanded;
                case format::databar_limited: return zf::DataBarLimited;
#endif
                case format::other: break;
            }
            return zf::None;
        }

        // Ours for what zxing-cpp found: its variants as their symbology.
        format our_format(const zf found) {
            switch (found) {
#if ZXING_VERSION_MAJOR >= 3
                case zf::QRCode: case zf::QRCodeModel1: case zf::QRCodeModel2: return format::qr_code;
                case zf::Aztec: case zf::AztecCode: case zf::AztecRune: return format::aztec;
                case zf::PDF417: case zf::CompactPDF417: return format::pdf417;
                case zf::Code39: case zf::Code39Std: case zf::Code39Ext: case zf::Code32: case zf::PZN: return format::code_39;
                case zf::ITF: case zf::ITF14: return format::itf;
                case zf::EAN13: case zf::ISBN: return format::ean_13;
                case zf::DataBar: case zf::DataBarOmni: case zf::DataBarStk: case zf::DataBarStkOmni: return format::databar;
                case zf::DataBarExp: case zf::DataBarExpStk: return format::databar_expanded;
                case zf::DataBarLtd: return format::databar_limited;
#else
                case zf::QRCode: return format::qr_code;
                case zf::Aztec: return format::aztec;
                case zf::PDF417: return format::pdf417;
                case zf::Code39: return format::code_39;
                case zf::ITF: return format::itf;
                case zf::EAN13: return format::ean_13;
                case zf::DataBar: return format::databar;
                case zf::DataBarExpanded: return format::databar_expanded;
                case zf::DataBarLimited: return format::databar_limited;
#endif
                case zf::MicroQRCode: return format::micro_qr_code;
                case zf::RMQRCode: return format::rmqr_code;
                case zf::DataMatrix: return format::data_matrix;
                case zf::MaxiCode: return format::maxicode;
                case zf::Code93: return format::code_93;
                case zf::Code128: return format::code_128;
                case zf::Codabar: return format::codabar;
                case zf::EAN8: return format::ean_8;
                case zf::UPCA: return format::upc_a;
                case zf::UPCE: return format::upc_e;
                default: return format::other;
            }
        }

        ZXing::ReaderOptions options_for(const formats &which) {
#if ZXING_VERSION_MAJOR >= 3
            std::vector<zf> list;
            for (const auto one: which.list()) list.push_back(zxing_format(one));
            ZXing::BarcodeFormats wanted{std::move(list)};
#else
            ZXing::BarcodeFormats wanted;
            for (const auto one: which.list()) wanted |= zxing_format(one);
#endif
            ZXing::ReaderOptions out;
            out.setFormats(wanted);
            out.setTryHarder(true);
            out.setTryRotate(true);
            out.setTryInvert(true);
            out.setTryDownscale(true);
            out.setReturnErrors(false);
            out.setTextMode(ZXing::TextMode::Plain); // not HRI's <LF> and <GS> for control characters
            return out;
        }

        std::string lower_letters_and_digits(const std::string_view text) {
            std::string out;
            for (const unsigned char c: text)
                if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
            return out;
        }

        // Most of the smaller one inside the other: the same barcode found twice
        bool overlaps(const sc::rect_i &a, const sc::rect_i &b) {
            const int left = std::max(a.left(), b.left()), top = std::max(a.top(), b.top());
            const int right = std::min(a.left() + a.width(), b.left() + b.width());
            const int bottom = std::min(a.top() + a.height(), b.top() + b.height());
            if (right <= left || bottom <= top) return false;
            const long long common = static_cast<long long>(right - left) * (bottom - top);
            const auto area = [](const sc::rect_i &r) { return static_cast<long long>(std::max(1, r.width())) * std::max(1, r.height()); };
            return common * 2 >= std::min(area(a), area(b));
        }

        // Pictures up to this many pixels are also read enlarged twice, which finds codes with too
        // few pixels to a module (under about 2.5) for reading as they are; larger ones have plenty
        // (a 300 dpi A4 page is about 8.7 million).
        constexpr long long enlarge_up_to = 6'000'000;

        std::vector<symbol> read_grey(const cv::Mat &grey, const formats &which) {
            const auto options = options_for(which);
            std::vector<symbol> out;
            const auto pass = [&](const cv::Mat &picture, const double scale) {
                for (const auto &found: ZXing::ReadBarcodes(
                         ZXing::ImageView(picture.data, picture.cols, picture.rows, ZXing::ImageFormat::Lum, static_cast<int>(picture.step)),
                         options)) {
                    if (!found.isValid()) continue;
                    symbol one;
                    one.format = our_format(found.format());
                    if (one.format != format::other && !which.contains(one.format)) continue; // a variant of one asked for
                    const auto &bytes = found.bytes();
                    one.bytes.assign(bytes.begin(), bytes.end());
                    one.text = found.text();
                    const auto &where = found.position();
                    const auto at = [scale](const auto &corner) { return sc::point{corner.x / scale, corner.y / scale}; };
                    one.corners = {at(where.topLeft()), at(where.topRight()), at(where.bottomRight()), at(where.bottomLeft())};
                    const auto bounds = one.corners.bounds();
                    const bool known = std::ranges::any_of(out, [&](const symbol &each) {
                        return each.format == one.format && each.bytes == one.bytes && overlaps(each.corners.bounds(), bounds);
                    });
                    if (!known) out.push_back(std::move(one));
                }
            };
            pass(grey, 1);
            if (static_cast<long long>(grey.cols) * grey.rows <= enlarge_up_to) {
                cv::Mat larger;
                cv::resize(grey, larger, {}, 2, 2, cv::INTER_CUBIC);
                pass(larger, 2);
            }
            std::ranges::sort(out, [](const symbol &a, const symbol &b) {
                const auto ab = a.corners.bounds(), bb = b.corners.bounds();
                return std::pair{ab.top(), ab.left()} < std::pair{bb.top(), bb.left()};
            });
            return out;
        }
    }

    std::string_view name(const format which) {
        switch (which) {
            case format::qr_code: return "QR Code";
            case format::micro_qr_code: return "Micro QR Code";
            case format::rmqr_code: return "rMQR Code";
            case format::data_matrix: return "Data Matrix";
            case format::aztec: return "Aztec";
            case format::pdf417: return "PDF417";
            case format::maxicode: return "MaxiCode";
            case format::code_39: return "Code 39";
            case format::code_93: return "Code 93";
            case format::code_128: return "Code 128";
            case format::codabar: return "Codabar";
            case format::itf: return "ITF";
            case format::ean_8: return "EAN-8";
            case format::ean_13: return "EAN-13";
            case format::upc_a: return "UPC-A";
            case format::upc_e: return "UPC-E";
            case format::databar: return "DataBar";
            case format::databar_expanded: return "DataBar Expanded";
            case format::databar_limited: return "DataBar Limited";
            case format::other: break;
        }
        return "other";
    }

    std::optional<format> format_named(const std::string_view text) {
        const auto wanted = lower_letters_and_digits(text);
        for (const auto one: all_formats)
            if (lower_letters_and_digits(name(one)) == wanted) return one;
        return std::nullopt;
    }

    bool matrix(const format which) {
        return which <= format::maxicode;
    }

    formats formats::all() {
        formats out;
        for (const auto one: all_formats) out = out | one;
        return out;
    }

    formats formats::matrix() {
        formats out;
        for (const auto one: all_formats)
            if (barcode::matrix(one)) out = out | one;
        return out;
    }

    formats formats::linear() {
        formats out;
        for (const auto one: all_formats)
            if (!barcode::matrix(one)) out = out | one;
        return out;
    }

    std::vector<format> formats::list() const {
        std::vector<format> out;
        for (const auto one: all_formats)
            if (contains(one)) out.push_back(one);
        return out;
    }

    sc::rect_i corners::bounds() const {
        const std::array xs{top_left.x(), top_right.x(), bottom_right.x(), bottom_left.x()};
        const std::array ys{top_left.y(), top_right.y(), bottom_right.y(), bottom_left.y()};
        const int left = static_cast<int>(std::floor(std::ranges::min(xs))), top = static_cast<int>(std::floor(std::ranges::min(ys)));
        const int right = static_cast<int>(std::ceil(std::ranges::max(xs))), bottom = static_cast<int>(std::ceil(std::ranges::max(ys)));
        return {left, top, std::max(1, right - left), std::max(1, bottom - top)};
    }

    sc::point corners::centre() const {
        return {(top_left.x() + top_right.x() + bottom_right.x() + bottom_left.x()) / 4,
                (top_left.y() + top_right.y() + bottom_right.y() + bottom_left.y()) / 4};
    }

    double corners::rotation_degrees() const {
        // The direction of the top and bottom edges, left to right (y grows downwards: clockwise)
        const double dx = (top_right.x() - top_left.x()) + (bottom_right.x() - bottom_left.x());
        const double dy = (top_right.y() - top_left.y()) + (bottom_right.y() - bottom_left.y());
        if (dx == 0 && dy == 0) return 0;
        return std::atan2(dy, dx) * 180 / std::numbers::pi;
    }

    reader::reader() : which_{formats::all()} {}

    reader::reader(const formats which) : which_{which} {
        if (which_.empty()) throw std::invalid_argument{"sc::barcode::reader: no formats to read"};
    }

    std::vector<symbol> reader::read(const grey_view &picture) const {
        if (!picture.pixels || picture.size.width() <= 0 || picture.size.height() <= 0)
            throw std::invalid_argument{"sc::barcode::reader::read: an empty picture"};
        const auto stride = picture.stride == 0 ? static_cast<std::ptrdiff_t>(picture.size.width()) : picture.stride;
        if (stride < picture.size.width()) throw std::invalid_argument{"sc::barcode::reader::read: a stride shorter than the width"};
        const cv::Mat grey{picture.size.height(), picture.size.width(), CV_8UC1, const_cast<std::uint8_t *>(picture.pixels), static_cast<std::size_t>(stride)};
        return read_grey(grey, which_);
    }

    std::vector<symbol> reader::read(const std::filesystem::path &file) const {
        const cv::Mat grey = cv::imread(file.string(), cv::IMREAD_GRAYSCALE);
        if (grey.empty()) throw std::runtime_error{"sc::barcode::reader::read: can't read " + file.string()};
        return read_grey(grey, which_);
    }

    std::vector<symbol> reader::read(const encoded &picture) const {
        cv::Mat grey;
        if (!picture.bytes.empty()) {
            const cv::Mat data{1, static_cast<int>(picture.bytes.size()), CV_8UC1, const_cast<char *>(picture.bytes.data())};
            grey = cv::imdecode(data, cv::IMREAD_GRAYSCALE);
        }
        if (grey.empty()) throw std::runtime_error{"sc::barcode::reader::read: can't decode the picture"};
        return read_grey(grey, which_);
    }
}
