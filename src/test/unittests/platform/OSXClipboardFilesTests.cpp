/*
 * InputLeap -- mouse and keyboard sharing utility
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

#include "platform/OSXClipboard.h"
#include "platform/OSXClipboardBMPConverter.h"

#include <gtest/gtest.h>

namespace inputleap {

namespace {

// a pasteboard of its own: these tests never touch the user's clipboard
struct PrivatePasteboard {
    PrivatePasteboard()
    {
        PasteboardCreate(kPasteboardUniqueName, &ref);
        PasteboardCopyName(ref, &name);
        PasteboardClear(ref);
    }
    ~PrivatePasteboard()
    {
        PasteboardClear(ref);
        CFRelease(name);
        CFRelease(ref);
    }
    void put(CFStringRef type, const std::string& data)
    {
        CFDataRef bytes = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(data.data()), data.size());
        PasteboardPutItemFlavor(ref, reinterpret_cast<PasteboardItemID>(1), type, bytes, kPasteboardFlavorNoFlags);
        CFRelease(bytes);
    }

    PasteboardRef ref = nullptr;
    CFStringRef name = nullptr;
};

void u32(std::string& s, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

// what macOS makes of an image: a 124 byte header with color masks
std::string macBitmap(std::int32_t width, std::int32_t height, std::uint32_t red, std::uint32_t green,
                      std::uint32_t blue, const std::string& pixels)
{
    std::string s = "BM";
    u32(s, 14 + 124 + static_cast<std::uint32_t>(pixels.size()));
    u32(s, 0);
    u32(s, 14 + 124);
    u32(s, 124);
    u32(s, static_cast<std::uint32_t>(width));
    u32(s, static_cast<std::uint32_t>(height));
    u32(s, 1 | (32 << 16));
    u32(s, 3);
    u32(s, static_cast<std::uint32_t>(pixels.size()));
    for (int i = 0; i < 4; ++i) u32(s, 0);
    u32(s, red);
    u32(s, green);
    u32(s, blue);
    s.resize(14 + 124, '\0');
    return s + pixels;
}

std::string plainHeader(std::uint32_t width, std::uint32_t height)
{
    std::string s;
    u32(s, 40);
    u32(s, width);
    u32(s, height);
    u32(s, 1 | (32 << 16));
    s.resize(40, '\0');
    return s;
}

} // namespace

TEST(OSXClipboardFilesTests, copiedFile_isRecognized)
{
    PrivatePasteboard pasteboard;
    pasteboard.put(CFSTR("public.file-url"), "file:///tmp/picture.png");
    pasteboard.put(CFSTR("public.utf8-plain-text"), "picture.png");

    OSXClipboard clipboard(pasteboard.name);
    clipboard.synchronize();
    EXPECT_TRUE(clipboard.hasFiles());
}

TEST(OSXClipboardFilesTests, textAndEmptyClipboard_haveNoFiles)
{
    PrivatePasteboard pasteboard;
    OSXClipboard clipboard(pasteboard.name);
    EXPECT_FALSE(clipboard.hasFiles());

    PasteboardClear(pasteboard.ref);    // as every copy starts
    pasteboard.put(CFSTR("public.utf16-plain-text"), std::string("h\0i\0", 4));
    clipboard.synchronize();
    EXPECT_FALSE(clipboard.hasFiles());
    EXPECT_TRUE(clipboard.has(IClipboard::kText));
}

TEST(OSXClipboardFilesTests, topDownBitfields_becomePlainBottomUp)
{
    // one column: blue-ish pixel on top, then another below
    const std::string bmp = macBitmap(1, -2, 0x00ff0000, 0x0000ff00, 0x000000ff, "BGRAbgra");
    EXPECT_EQ(plainHeader(1, 2) + "bgraBGRA", OSXClipboardBMPConverter().toIClipboard(bmp));
}

TEST(OSXClipboardFilesTests, otherColorOrder_isReordered)
{
    const std::string bmp = macBitmap(1, 1, 0x000000ff, 0x0000ff00, 0x00ff0000, "RGBA");
    EXPECT_EQ(plainHeader(1, 1) + "BGRA", OSXClipboardBMPConverter().toIClipboard(bmp));
}

TEST(OSXClipboardFilesTests, truncatedImage_isNotReadPastItsEnd)
{
    // claims far more pixels than it has: left to the old path, unchanged
    const std::string bmp = macBitmap(30000, -30000, 0x00ff0000, 0x0000ff00, 0x000000ff, "BGRA");
    EXPECT_EQ(bmp.substr(14, 40) + "BGRA", OSXClipboardBMPConverter().toIClipboard(bmp));
}

} // namespace inputleap
