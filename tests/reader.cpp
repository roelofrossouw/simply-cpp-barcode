// sc::barcode::reader on QR codes made with sc-qrencode, as they come in scans and photos: sharp,
// turned 30, 45, 90, 180 and -60 degrees, small (1.1 pixels to a module), noisy, blurred and JPEG-compressed,
// light on dark, binary, two on a 200 dpi page among text; and on the other formats (Data Matrix,
// Aztec, PDF417, Code 128, EAN-13), made with zxing-cpp's writer where it has one (Homebrew's), else
// read from tests/data (format-*.png, written by this test: SC_BARCODE_WRITE_FIXTURES=1). Also the
// formats asked for, the names, files and encoded pictures, and the arguments refused.
#include <sc/barcode/barcode.h>
#include <sc/qrencode/qrencode.h>
#include <sc_test.h>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <random>
#include <string>

#if __has_include(<ZXing/CreateBarcode.h>)
#include <ZXing/CreateBarcode.h>
#include <ZXing/WriteBarcode.h>
#define SC_BARCODE_CAN_WRITE 1
#endif

namespace {
    using sc::barcode::format;

    // A QR code as sc-qrencode draws it, module_pixels a module, with its quiet zone
    cv::Mat qr(const sc::qrencode::code &code, const int module_pixels = 4) {
        const auto png = code.png(module_pixels);
        const cv::Mat data{1, static_cast<int>(png.size()), CV_8UC1, const_cast<char *>(png.data())};
        return cv::imdecode(data, cv::IMREAD_GRAYSCALE);
    }

    // Turned clockwise by degrees on a white ground big enough to hold it all
    cv::Mat turned(const cv::Mat &grey, const double degrees) {
        // (y grows downwards, so this turns clockwise on the screen)
        const double radians = degrees * 3.14159265358979323846 / 180, c = std::cos(radians), s = std::sin(radians);
        const int width = static_cast<int>(std::ceil(std::abs(grey.cols * c) + std::abs(grey.rows * s)));
        const int height = static_cast<int>(std::ceil(std::abs(grey.cols * s) + std::abs(grey.rows * c)));
        const double cx = grey.cols / 2.0, cy = grey.rows / 2.0;
        const cv::Matx23d turn{c, -s, width / 2.0 - (c * cx - s * cy), s, c, height / 2.0 - (s * cx + c * cy)};
        cv::Mat out;
        cv::warpAffine(grey, out, turn, {width, height}, cv::INTER_LINEAR, cv::BORDER_CONSTANT, 255);
        return out;
    }

    cv::Mat bordered(const cv::Mat &grey, const int margin) {
        cv::Mat out;
        cv::copyMakeBorder(grey, out, margin, margin, margin, margin, cv::BORDER_CONSTANT, 255);
        return out;
    }

    sc::barcode::grey_view view_of(const cv::Mat &grey) {
        return {grey.data, {grey.cols, grey.rows}, static_cast<std::ptrdiff_t>(grey.step)};
    }

    std::vector<sc::barcode::symbol> read(const cv::Mat &grey, const sc::barcode::formats which = sc::barcode::formats::all()) {
        return sc::barcode::reader{which}.read(view_of(grey));
    }

    bool near(const double a, const double b, const double within) { return std::abs(a - b) <= within; }

    // The turn between -180 and 180, as rotation_degrees() gives it
    double normal(double degrees) {
        while (degrees > 180) degrees -= 360;
        while (degrees <= -180) degrees += 360;
        return degrees;
    }

    // The other formats: zxing-cpp's writer, else tests/data
    cv::Mat other_format(const std::string &name, const std::string &text) {
        const auto fixture = std::string{SC_BARCODE_TEST_DATA} + "/format-" + name + ".png";
#ifdef SC_BARCODE_CAN_WRITE
        const auto symbol = ZXing::CreateBarcodeFromText(text, ZXing::CreatorOptions{ZXing::BarcodeFormatFromString(name)});
        const auto image = ZXing::WriteBarcodeToImage(symbol, ZXing::WriterOptions{}.scale(4).addQuietZones(true));
        cv::Mat out{image.height(), image.width(), CV_8UC1, const_cast<uint8_t *>(image.data()), static_cast<size_t>(image.rowStride())};
        out = out.clone();
        if (std::getenv("SC_BARCODE_WRITE_FIXTURES")) cv::imwrite(fixture, out);
#else
        (void) text;
        cv::Mat out = cv::imread(fixture, cv::IMREAD_GRAYSCALE);
        if (out.empty()) {
            std::cerr << "can't read " << fixture << "\n";
            std::exit(1);
        }
#endif
        return bordered(out, 40);
    }
}

int main() {
    const std::string invoice = "https://example.com/invoice/2026-12-0042?amount=1499.00";
    const sc::qrencode::code invoice_code{invoice};
    const cv::Mat sharp = bordered(qr(invoice_code), 30);

    SECTION("Sharp: format, text, bytes, corners");
    {
        const auto found = read(sharp);
        CHECK_EQ(found.size(), std::size_t{1});
        CHECK(found.size() == 1 && found[0].format == format::qr_code && found[0].text == invoice && found[0].bytes == invoice);
        if (found.size() == 1) {
            // 30 white pixels, then 4 modules of quiet zone at 4 pixels: the code from 46 on
            const auto &c = found[0].corners;
            const double side = invoice_code.size() * 4;
            CHECK_MSG(near(c.top_left.x(), 46, 4) && near(c.top_left.y(), 46, 4), "top left at " + std::to_string(c.top_left.x()) + "," + std::to_string(c.top_left.y()));
            CHECK(near(c.bottom_right.x(), 46 + side, 5) && near(c.bottom_right.y(), 46 + side, 5));
            CHECK(near(c.rotation_degrees(), 0, 2));
            CHECK(near(c.centre().x(), 46 + side / 2, 3));
            CHECK(c.bounds().width() > side - 8 && c.bounds().width() < side + 8);
        }
    }

    SECTION("Turned any way: found, the corners turned with it");
    for (const double degrees: {30.0, 45.0, 90.0, 180.0, -60.0}) {
        const auto found = read(bordered(turned(sharp, degrees), 20));
        CHECK_MSG(found.size() == 1 && found[0].text == invoice, "turned " + std::to_string(degrees));
        if (found.size() == 1)
            CHECK_MSG(near(normal(found[0].corners.rotation_degrees() - degrees), 0, 3),
                      "turned " + std::to_string(degrees) + ", read as " + std::to_string(found[0].corners.rotation_degrees()));
    }

    SECTION("Small: 1.1 pixels to a module, found enlarged; the corners in the picture's pixels");
    {
        cv::Mat small;
        cv::resize(qr(invoice_code, 8), small, {}, 0.14, 0.14, cv::INTER_AREA);
        small = bordered(small, 25);
        const auto found = read(small);
        CHECK(found.size() == 1 && found[0].text == invoice);
        if (found.size() == 1) CHECK(found[0].corners.bounds().width() < invoice_code.size() * 1.12 + 6);
    }

    SECTION("Small and turned 20 degrees (a licence disc's QR on a 200 dpi scan)");
    {
        const sc::qrencode::code disc{"DISC|ZA|CA 123-456|2027-03-31|VIN AAVZZZ6RZ8U012345"};
        cv::Mat small;
        cv::resize(qr(disc, 10), small, {}, 0.25, 0.25, cv::INTER_AREA);
        const auto found = read(bordered(turned(small, 20), 30));
        CHECK(found.size() == 1 && found[0].text == "DISC|ZA|CA 123-456|2027-03-31|VIN AAVZZZ6RZ8U012345");
    }

    SECTION("Noisy: grain, blur and JPEG at quality 30");
    {
        cv::Mat noisy;
        cv::resize(sharp, noisy, {}, 0.75, 0.75, cv::INTER_AREA);
        cv::Mat grain{noisy.size(), CV_16SC1};
        cv::randn(grain, 0, 35);
        noisy.convertTo(noisy, CV_16SC1);
        noisy += grain;
        noisy.convertTo(noisy, CV_8UC1);
        cv::GaussianBlur(noisy, noisy, {0, 0}, 0.8);
        std::vector<uchar> jpeg;
        cv::imencode(".jpg", noisy, jpeg, {cv::IMWRITE_JPEG_QUALITY, 30});
        const std::string bytes{jpeg.begin(), jpeg.end()};
        const auto found = sc::barcode::reader{{format::qr_code}}.read(sc::barcode::encoded{bytes});
        CHECK(found.size() == 1 && found[0].text == invoice);
    }

    SECTION("Light on dark");
    {
        cv::Mat inverted;
        cv::bitwise_not(sharp, inverted);
        const auto found = read(bordered(inverted, 10));
        CHECK(found.size() == 1 && found[0].text == invoice);
    }

    SECTION("Text over lines (a vCard): the line breaks kept");
    {
        const std::string card = "BEGIN:VCARD\nVERSION:3.0\nN:Smith;Jan\nEMAIL:jan@example.com\nEND:VCARD";
        const auto found = read(bordered(qr(sc::qrencode::code{card}), 20));
        CHECK(found.size() == 1 && found[0].text == card);
        const std::string accented = "Café Zoë, Stellenbosch";
        const auto utf8 = read(bordered(qr(sc::qrencode::code{accented}), 20));
        CHECK(utf8.size() == 1 && utf8[0].text == accented);
    }

    SECTION("Binary: the bytes as encoded");
    {
        std::string data;
        for (int i = 0; i < 200; ++i) data += static_cast<char>((i * 73 + 5) % 256);
        const auto found = read(bordered(qr(sc::qrencode::code::binary(data)), 20));
        CHECK(found.size() == 1 && found[0].bytes == data);
    }

    SECTION("Two on a 200 dpi page among text: top to bottom");
    {
        cv::Mat page{2200, 1700, CV_8UC1, cv::Scalar{255}};
        for (int line = 0; line < 30; ++line)
            cv::putText(page, "Invoice line " + std::to_string(line) + "  Widget, blue, 12 x R 124.95  0042-" + std::to_string(line * 7),
                        {120, 300 + line * 50}, cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar{0}, 2);
        const sc::qrencode::code top{"https://example.com/pay/0042"};
        const cv::Mat top_qr = qr(top, 4);
        top_qr.copyTo(page(cv::Rect{1300, 60, top_qr.cols, top_qr.rows}));
        cv::Mat bottom_qr = turned(qr(invoice_code, 3), 12);
        bottom_qr.copyTo(page(cv::Rect{200, 1850, bottom_qr.cols, bottom_qr.rows}));
        cv::GaussianBlur(page, page, {0, 0}, 0.6);
        const auto found = read(page);
        CHECK_EQ(found.size(), std::size_t{2});
        CHECK(found.size() == 2 && found[0].text == "https://example.com/pay/0042" && found[1].text == invoice);
        CHECK(found.size() == 2 && found[0].corners.bounds().left() > 1290 && found[1].corners.bounds().top() > 1840);
    }

    SECTION("The other formats");
    {
        struct sample {
            std::string zxing_name;
            std::string text;
            format expected;
        };
        for (const auto &one: {sample{"DataMatrix", "SN 4711-0815 LOT 26A", format::data_matrix},
                               sample{"Aztec", "TICKET 0042 SEAT 12C", format::aztec},
                               sample{"PDF417", "ID 8001015009087 SMITH J", format::pdf417},
                               sample{"Code128", "INV-2026-0042", format::code_128},
                               sample{"EAN13", "6001234567899", format::ean_13}}) {
            const auto picture = other_format(one.zxing_name, one.text);
            const auto found = read(picture);
            CHECK_MSG(found.size() == 1 && found[0].format == one.expected && found[0].text == one.text,
                      one.zxing_name + ": " + (found.empty() ? std::string{"nothing"} : std::string{sc::barcode::name(found[0].format)} + " " + found[0].text));
            // Turned a quarter (and the matrix ones 30 degrees)
            const auto quarter = read(bordered(turned(picture, 90), 10), {one.expected});
            CHECK_MSG(quarter.size() == 1 && quarter[0].text == one.text, one.zxing_name + " turned 90");
            if (sc::barcode::matrix(one.expected) && one.expected != format::pdf417) {
                const auto slanted = read(bordered(turned(picture, 30), 10), {one.expected});
                CHECK_MSG(slanted.size() == 1 && slanted[0].text == one.text, one.zxing_name + " turned 30");
            }
        }
    }

    SECTION("Only the formats asked for");
    {
        CHECK(read(sharp, {format::data_matrix, format::code_128}).empty());
        CHECK_EQ(read(sharp, sc::barcode::formats::matrix()).size(), std::size_t{1});
        CHECK(read(sharp, sc::barcode::formats::linear()).empty());
    }

    SECTION("Formats: names and sets");
    {
        CHECK(sc::barcode::name(format::qr_code) == "QR Code" && sc::barcode::name(format::ean_13) == "EAN-13");
        CHECK(sc::barcode::format_named("qr-code") == format::qr_code && sc::barcode::format_named("QRCODE") == format::qr_code);
        CHECK(sc::barcode::format_named("data_matrix") == format::data_matrix && sc::barcode::format_named("EAN 13") == format::ean_13);
        CHECK(!sc::barcode::format_named("other") && !sc::barcode::format_named("qr"));
        const sc::barcode::formats some{format::qr_code, format::upc_a};
        CHECK(some.contains(format::qr_code) && some.contains(format::upc_a) && !some.contains(format::aztec));
        CHECK((some.list() == std::vector{format::qr_code, format::upc_a}));
        CHECK(sc::barcode::formats::all() == (sc::barcode::formats::matrix() | sc::barcode::formats::linear()));
        CHECK_EQ(sc::barcode::formats::all().list().size(), std::size_t{19});
        CHECK(sc::barcode::formats{}.empty() && (sc::barcode::formats{} | format::aztec).contains(format::aztec));
        CHECK(sc::barcode::reader{}.which() == sc::barcode::formats::all());
    }

    SECTION("A file; nothing there; the arguments refused");
    {
        const auto file = std::filesystem::temp_directory_path() / ("sc-barcode-test-" + std::to_string(std::random_device{}()) + ".png");
        cv::imwrite(file.string(), sharp);
        const auto found = sc::barcode::reader{}.read(file);
        std::filesystem::remove(file);
        CHECK(found.size() == 1 && found[0].text == invoice);
        const auto png = invoice_code.png(4);
        CHECK_EQ(sc::barcode::reader{}.read(sc::barcode::encoded{png}).size(), std::size_t{1});

        const cv::Mat blank{300, 400, CV_8UC1, cv::Scalar{255}};
        CHECK(read(blank).empty());
        CHECK_THROWS_AS((void) sc::barcode::reader{}.read(file), std::runtime_error);
        CHECK_THROWS_AS((void) sc::barcode::reader{}.read(sc::barcode::encoded{"not a picture"}), std::runtime_error);
        CHECK_THROWS_AS((void) sc::barcode::reader{}.read(sc::barcode::encoded{}), std::runtime_error);
        CHECK_THROWS_AS((void) sc::barcode::reader{}.read(sc::barcode::grey_view{}), std::invalid_argument);
        CHECK_THROWS_AS((void) sc::barcode::reader{}.read(sc::barcode::grey_view{blank.data, {400, 300}, 100}), std::invalid_argument);
        CHECK_THROWS_AS(sc::barcode::reader{sc::barcode::formats{}}, std::invalid_argument);
    }

    TEST_SUMMARY();
}
