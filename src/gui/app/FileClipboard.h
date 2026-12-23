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

#pragma once

#include <QObject>
#include <QStringList>

class QTimer;

/* The files on this computer's clipboard (docs/file-copy.md §6): tells when
 * the user copies files, and puts received ones there for a normal paste.
 */
class FileClipboard : public QObject
{
    Q_OBJECT

public:
    explicit FileClipboard(QObject* parent = nullptr);

    void setWatching(bool on);
    // Existing local files or folders, as absolute paths. filesCopied() is
    // not emitted for them.
    void publish(const QStringList& paths);

signals:
    void filesCopied(const QStringList& paths);

private:
    void check();

    bool m_watching = false;
    QTimer* m_timer = nullptr;   // macOS: the poll; elsewhere: settles a burst of changes
#if defined(Q_OS_MACOS)
    qint64 m_changeCount = -1;
#endif
};
