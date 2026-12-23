/*  InputLeap -- mouse and keyboard sharing utility
    Copyright (C) - Nicolas Antomarioni (nantomarioni@gmail.com)

    This package is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public License
    found in the file LICENSE that should have accompanied this file.

    This package is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <AppKit/AppKit.h>

#include <QString>
#include <QStringList>

namespace FileClipboardMac {

qint64 changeCount()
{
    return [[NSPasteboard generalPasteboard] changeCount];
}

bool hasFiles()
{
    return [[NSPasteboard generalPasteboard] availableTypeFromArray:@[ NSPasteboardTypeFileURL ]] != nil;
}

bool isOurs(const QString& mimeType)
{
    // how Qt names a custom MIME type on the pasteboard
    NSString* type = (QStringLiteral("com.trolltech.anymime.") + QString(mimeType).replace(QLatin1Char('/'), QLatin1String("--"))).toNSString();
    return [[NSPasteboard generalPasteboard] availableTypeFromArray:@[ type ]] != nil;
}

QStringList files()
{
    QStringList paths;
    @autoreleasepool {
        NSArray* urls = [[NSPasteboard generalPasteboard] readObjectsForClasses:@[ [NSURL class] ]
                                                                        options:@{ NSPasteboardURLReadingFileURLsOnlyKey : @YES }];
        for (NSURL* url in urls) {
            // Finder may give a file reference URL (file:///.file/id=…)
            NSString* path = [[url filePathURL] path];
            if (path != nil) paths << QString::fromNSString(path);
        }
    }
    return paths;
}

} // namespace FileClipboardMac
