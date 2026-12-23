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

#include "FileTrial.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <QUuid>

namespace {
QString tr(const char* text) { return QCoreApplication::translate("FileTrial", text); }
} // namespace

namespace FileTrial {

QJsonObject pack(const QStringList& paths, QString* error)
{
    auto fail = [&](const QString& why) {
        if (error != nullptr) *error = why;
        return QJsonObject();
    };
    if (paths.isEmpty()) {
        return fail(tr("no files"));
    }
    if (paths.size() > kMaxFiles) {
        return fail(tr("the trial takes up to %1 files").arg(kMaxFiles));
    }
    QJsonArray files;
    qint64 total = 0;
    for (const QString& path : paths) {
        const QFileInfo info(path);
        if (!info.isFile()) {
            return fail(tr("%1 is not a plain file; the trial does not take folders").arg(info.fileName()));
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return fail(tr("cannot read %1: %2").arg(info.fileName(), file.errorString()));
        }
        // one byte past the limit, whatever the size claims
        const QByteArray data = file.read(kMaxBytes - total + 1);
        if (file.error() != QFileDevice::NoError) {
            return fail(tr("cannot read %1: %2").arg(info.fileName(), file.errorString()));
        }
        total += data.size();
        if (total > kMaxBytes) {
            return fail(tr("the trial takes up to %1 KB in all").arg(kMaxBytes / 1024));
        }
        QJsonObject entry;
        entry.insert(QStringLiteral("name"), info.fileName());
        entry.insert(QStringLiteral("data"), QString::fromLatin1(data.toBase64()));
        files.append(entry);
    }
    QJsonObject message;
    message.insert(QStringLiteral("files"), files);
    return message;
}

bool safeName(const QString& name)
{
    static const QRegularExpression forbidden(QStringLiteral("[\\x00-\\x1f<>:\"/\\\\|?*]"));
    static const QRegularExpression device(QStringLiteral("^(con|prn|aux|nul|com[0-9]|lpt[0-9])\\s*(\\..*)?$"),
                                           QRegularExpression::CaseInsensitiveOption);
    return !name.isEmpty() && name.toUtf8().size() <= 255 && !name.contains(forbidden) && !device.match(name).hasMatch()
           && !name.endsWith(QLatin1Char('.')) && !name.endsWith(QLatin1Char(' '));   // covers "." and ".."
}

QStringList unpack(const QJsonObject& message, const QString& root, QString* error)
{
    auto fail = [&](const QString& why) {
        if (error != nullptr) *error = why;
        return QStringList();
    };
    const QJsonArray files = message.value(QStringLiteral("files")).toArray();
    if (files.isEmpty() || files.size() > kMaxFiles) {
        return fail(tr("%1 files").arg(files.size()));
    }
    // everything is checked before anything is written
    QList<QPair<QString, QByteArray>> contents;
    QSet<QString> seen;
    qint64 total = 0;
    for (const QJsonValue& value : files) {
        const QString name = value.toObject().value(QStringLiteral("name")).toString();
        if (!safeName(name)) {
            return fail(tr("the name \"%1\" cannot be used").arg(name));
        }
        const QString folded = name.normalized(QString::NormalizationForm_C).toCaseFolded();
        if (seen.contains(folded)) {
            return fail(tr("two files are called %1").arg(name));
        }
        seen.insert(folded);
        const auto data = QByteArray::fromBase64Encoding(value.toObject().value(QStringLiteral("data")).toString().toLatin1(),
                                                         QByteArray::AbortOnBase64DecodingErrors);
        if (!data) {
            return fail(tr("%1 arrived damaged").arg(name));
        }
        total += data.decoded.size();
        if (total > kMaxBytes) {
            return fail(tr("more than %1 KB").arg(kMaxBytes / 1024));
        }
        contents.append({name, data.decoded});
    }

    const QString folder = QDir(root).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!QDir().mkpath(folder)) {
        return fail(tr("cannot create %1").arg(folder));
    }
    QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    QStringList paths;
    for (const auto& [name, data] : contents) {
        QFile file(QDir(folder).filePath(name));
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(data) != data.size() || !file.flush()) {
            const QString why = file.errorString();
            file.close();
            QDir(folder).removeRecursively();
            return fail(tr("cannot write %1: %2").arg(name, why));
        }
        paths << file.fileName();
    }
    return paths;
}

} // namespace FileTrial
