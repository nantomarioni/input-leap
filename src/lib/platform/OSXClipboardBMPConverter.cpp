/*
 * InputLeap -- mouse and keyboard sharing utility
 * Copyright (C) 2014-2016 Symless Ltd.
 * Patch by Ryan Chapman
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "base/BitUtilities.h"
#include "platform/OSXClipboardBMPConverter.h"
#include "base/Log.h"

namespace inputleap {

// BMP file header structure
struct CBMPHeader {
public:
    std::uint16_t type;
    std::uint32_t size;
    std::uint16_t reserved1;
    std::uint16_t reserved2;
    std::uint32_t offset;
};

namespace {

// macOS writes 32 bit images top row first, with the position of each color
// given by masks that follow the 40 byte header.  Only that header is sent, so
// rewrite the image as what the other end expects: bottom row first, BGRX, no
// masks.  Returns an empty string for any other kind of image.
std::string convertBitfields(const std::string& bmp, std::uint32_t offset)
{
    const std::size_t kFileHeader = 14;
    const std::size_t kInfoHeader = 40;
    const std::uint32_t kBitfields = 3;

    if (bmp.size() < kFileHeader + kInfoHeader + 12) {
        return {};
    }
    const auto* info = reinterpret_cast<const std::uint8_t*>(bmp.data()) + kFileHeader;
    if ((info[14] | (info[15] << 8)) != 32 || load_little_endian_u32(info + 16) != kBitfields) {
        return {};
    }

    const std::int64_t width = static_cast<std::int32_t>(load_little_endian_u32(info + 4));
    const std::int64_t signedHeight = static_cast<std::int32_t>(load_little_endian_u32(info + 8));
    const bool topDown = signedHeight < 0;
    const std::int64_t height = topDown ? -signedHeight : signedHeight;
    if (width <= 0 || height == 0 || offset > bmp.size() ||
        height > static_cast<std::int64_t>((bmp.size() - offset) / 4) / width) {
        return {};
    }

    // byte of each color within a pixel, in blue, green, red order
    int source[3];
    for (int color = 0; color < 3; ++color) {
        switch (load_little_endian_u32(info + kInfoHeader + 4 * (2 - color))) {
        case 0x000000ffu: source[color] = 0; break;
        case 0x0000ff00u: source[color] = 1; break;
        case 0x00ff0000u: source[color] = 2; break;
        case 0xff000000u: source[color] = 3; break;
        default: return {};
        }
    }
    const int alpha = 6 - source[0] - source[1] - source[2];
    if (alpha < 0 || alpha > 3) {
        return {};
    }

    const std::size_t stride = static_cast<std::size_t>(width) * 4;
    const std::size_t rows = static_cast<std::size_t>(height);
    std::string dib(kInfoHeader + stride * rows, '\0');
    auto* out = reinterpret_cast<std::uint8_t*>(&dib[0]);
    std::uint8_t* header = out;     // the store functions advance it
    store_little_endian_u32(header, kInfoHeader);
    store_little_endian_u32(header, static_cast<std::uint32_t>(width));
    store_little_endian_u32(header, static_cast<std::uint32_t>(height));
    store_little_endian_u16(header, 1);
    store_little_endian_u16(header, 32);
    // the rest stays 0: no compression, default resolution

    const auto* pixels = reinterpret_cast<const std::uint8_t*>(bmp.data()) + offset;
    for (std::size_t row = 0; row < rows; ++row) {
        const std::uint8_t* src = pixels + stride * (topDown ? rows - 1 - row : row);
        std::uint8_t* dst = out + kInfoHeader + stride * row;
        for (std::size_t x = 0; x < stride; x += 4) {
            dst[x] = src[x + source[0]];
            dst[x + 1] = src[x + source[1]];
            dst[x + 2] = src[x + source[2]];
            dst[x + 3] = src[x + alpha];
        }
    }
    return dib;
}

} // namespace

OSXClipboardBMPConverter::OSXClipboardBMPConverter()
{
    // do nothing
}

OSXClipboardBMPConverter::~OSXClipboardBMPConverter()
{
    // do nothing
}

IClipboard::EFormat
OSXClipboardBMPConverter::getFormat() const
{
    return IClipboard::kBitmap;
}

CFStringRef
OSXClipboardBMPConverter::getOSXFormat() const
{
    // TODO: does this only work with Windows?
    return CFSTR("com.microsoft.bmp");
}

std::string OSXClipboardBMPConverter::fromIClipboard(const std::string& bmp) const
{
    LOG_DEBUG1("ENTER OSXClipboardBMPConverter::doFromIClipboard()");
    // create BMP image
    std::uint8_t header[14];
    std::uint8_t* dst = header;
    store_little_endian_u8(dst, 'B');
    store_little_endian_u8(dst, 'M');
    store_little_endian_u32(dst, 14 + bmp.size());
    store_little_endian_u16(dst, 0);
    store_little_endian_u16(dst, 0);
    store_little_endian_u32(dst, 14 + 40);
    return std::string(reinterpret_cast<const char*>(header), 14) + bmp;
}

std::string OSXClipboardBMPConverter::toIClipboard(const std::string& bmp) const
{
    // make sure data is big enough for a BMP file
    if (bmp.size() <= 14 + 40) {
        return {};
    }

    // check BMP file header
    const std::uint8_t* rawBMPHeader = reinterpret_cast<const std::uint8_t*>(bmp.data());
    if (rawBMPHeader[0] != 'B' || rawBMPHeader[1] != 'M') {
        return {};
    }

    // get offset to image data
    std::uint32_t offset = load_little_endian_u32(rawBMPHeader + 10);

    std::string dib = convertBitfields(bmp, offset);
    if (!dib.empty()) {
        return dib;
    }

    // construct BMP
    if (offset == 14 + 40) {
        return bmp.substr(14);
    }
    else {
        return bmp.substr(14, 40) + bmp.substr(offset, bmp.size() - offset);
    }
}

} // namespace inputleap
