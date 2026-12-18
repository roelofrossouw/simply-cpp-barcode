// sc-barcode's reader: the barcodes in pictures, every common format or the ones asked for, each with
// its format, where it lies (its corners and how far it's turned) and what it holds.
//
//     sc-barcode-read disc.jpg invoice.png
//     sc-barcode-read --format qr-code --format data-matrix scan.png
#include <sc/barcode/barcode.h>

#include <sc/core/params.h>

#include <cctype>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char **argv) {
    const sc::params args{argc, argv, {
        {"description", "Reads the barcodes in pictures (scans or photos): QR codes, Data Matrix, Aztec, PDF417, "
                        "MaxiCode and the linear codes (Code 128, EAN-13, ...), and prints what each holds and where it is."},
        {"options", {
            {"format", {{"short", "f"}, {"multiple", true}, {"value", "NAME"},
                        {"help", "read only this format (again for more): qr-code, micro-qr-code, rmqr-code, data-matrix, aztec, pdf417, "
                                 "maxicode, code-39, code-93, code-128, codabar, itf, ean-8, ean-13, upc-a, upc-e, databar, "
                                 "databar-expanded, databar-limited"}}}}},
        {"extra", {{"pictures", {{"required", true}, {"help", "JPEG, PNG or other pictures OpenCV reads"}}}}}}};

    sc::barcode::formats which;
    for (const auto &each: args["format"]) {
        const auto name = each.get<std::string>();
        const auto one = sc::barcode::format_named(name);
        if (!one) {
            std::cerr << "no format named " << name << "\n";
            return 2;
        }
        which = which | *one;
    }
    const sc::barcode::reader reader{which.empty() ? sc::barcode::formats::all() : which};

    int status = 0;
    for (const auto &each: args["pictures"]) {
        const std::filesystem::path file = each.get<std::string>();
        try {
            const auto found = reader.read(file);
            std::cout << file.string() << ": " << found.size() << (found.size() == 1 ? " barcode\n" : " barcodes\n");
            for (const auto &code: found) {
                std::cout << "  " << sc::barcode::name(code.format) << " at " << code.corners.bounds() << ", turned "
                          << std::fixed << std::setprecision(0) << code.corners.rotation_degrees() << "°: ";
                bool text = true; // no control characters but line breaks and tabs
                for (const unsigned char c: code.bytes) text = text && (c >= 0x20 || c == '\n' || c == '\r' || c == '\t');
                if (text) std::cout << code.text << "\n";
                else std::cout << code.bytes.size() << " bytes of binary data\n";
            }
        } catch (const std::exception &failed) {
            std::cerr << failed.what() << "\n";
            status = 1;
        }
    }
    return status;
}
