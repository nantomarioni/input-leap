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

#include "FileClipboard.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QTimer>
#include <QUrl>

#if defined(Q_OS_MACOS)
// FileClipboard_mac.mm
namespace FileClipboardMac {
qint64 changeCount();
bool hasFiles();          // reads types only, never the content
bool isOurs(const QString& mimeType);
QStringList files();
} // namespace FileClipboardMac
#endif

namespace {
// Marks a clipboard this app filled, so it is not offered back.
const QString kMarker = QStringLiteral("application/x-input-leap-files");
const int kPollMs = 500;
const int kSettleMs = 200;
} // namespace

FileClipboard::FileClipboard(QObject* parent) :
    QObject(parent)
{
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &FileClipboard::check);
#if defined(Q_OS_MACOS)
    // Qt sees other apps' changes only when this one is activated
    m_timer->setInterval(kPollMs);
#else
    m_timer->setSingleShot(true);
    m_timer->setInterval(kSettleMs);
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this]() {
        if (m_watching) m_timer->start();
    });
#endif
}

void FileClipboard::setWatching(bool on)
{
    if (m_watching == on) {
        return;
    }
    m_watching = on;
#if defined(Q_OS_MACOS)
    if (on) {
        m_changeCount = FileClipboardMac::changeCount();   // what is there already is not a new copy
        m_timer->start();
        return;
    }
#endif
    m_timer->stop();
}

void FileClipboard::publish(const QStringList& paths)
{
    QList<QUrl> urls;
    for (const QString& path : paths) {
        urls << QUrl::fromLocalFile(path);
    }
    auto* data = new QMimeData;
    data->setText(QString());   // or Qt exports the paths as text too
    data->setUrls(urls);
    data->setData(kMarker, QByteArrayLiteral("1"));
    QGuiApplication::clipboard()->setMimeData(data);
#if defined(Q_OS_MACOS)
    m_changeCount = FileClipboardMac::changeCount();
#endif
}

void FileClipboard::check()
{
    QStringList paths;
#if defined(Q_OS_MACOS)
    const qint64 count = FileClipboardMac::changeCount();
    if (count == m_changeCount) {
        return;
    }
    m_changeCount = count;
    if (!FileClipboardMac::hasFiles() || FileClipboardMac::isOurs(kMarker)) {
        return;
    }
    paths = FileClipboardMac::files();
#else
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    if (data == nullptr || !data->hasUrls() || data->hasFormat(kMarker)) {
        return;
    }
    const QList<QUrl> urls = data->urls();
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) paths << url.toLocalFile();
    }
#endif
    if (!paths.isEmpty()) {
        emit filesCopied(paths);
    }
}
