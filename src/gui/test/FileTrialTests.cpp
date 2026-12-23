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

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>

#include <gtest/gtest.h>

namespace {

QString write(const QTemporaryDir& dir, const QString& name, const QByteArray& data)
{
    QFile file(dir.filePath(name));
    EXPECT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(data);
    return file.fileName();
}

QByteArray read(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QJsonObject message(const QStringList& names)
{
    QJsonArray files;
    for (const QString& name : names) {
        files.append(QJsonObject{{QStringLiteral("name"), name}, {QStringLiteral("data"), QStringLiteral("YQ==")}});
    }
    return QJsonObject{{QStringLiteral("files"), files}};
}

int entries(const QTemporaryDir& dir)
{
    return int(QDir(dir.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size());
}

} // namespace

TEST(FileTrial, carriesNamesAndBytesUnchanged)
{
    QTemporaryDir from, to;
    const QByteArray binary = QByteArray::fromHex("00ff0a0d1a5c") + QByteArray(5000, '\0');
    const QString accented = QString::fromUtf8("informe ñandú 日本.png");
    QString error;
    const QJsonObject packed = FileTrial::pack({write(from, accented, binary), write(from, QStringLiteral("empty"), QByteArray())}, &error);
    ASSERT_FALSE(packed.isEmpty()) << error.toStdString();
    const QStringList got = FileTrial::unpack(packed, to.path(), &error);
    ASSERT_EQ(got.size(), 2) << error.toStdString();
    EXPECT_TRUE(got[0].endsWith(QLatin1Char('/') + accented));
    EXPECT_EQ(read(got[0]), binary);
    EXPECT_TRUE(QFile::exists(got[1]));
    EXPECT_TRUE(read(got[1]).isEmpty());
}

TEST(FileTrial, refusesWhatItCannotSend)
{
    QTemporaryDir dir;
    QString error;
    EXPECT_TRUE(FileTrial::pack({dir.path()}, &error).isEmpty());                         // a folder
    EXPECT_TRUE(FileTrial::pack({dir.filePath(QStringLiteral("gone"))}, &error).isEmpty());
    const QString atLimit = write(dir, QStringLiteral("limit"), QByteArray(int(FileTrial::kMaxBytes), 'x'));
    const QString one = write(dir, QStringLiteral("one"), "1");
    EXPECT_FALSE(FileTrial::pack({atLimit}, &error).isEmpty());
    EXPECT_TRUE(FileTrial::pack({atLimit, one}, &error).isEmpty());                       // the total counts
}

TEST(FileTrial, refusesHostileNamesAndWritesNothing)
{
    const QStringList bad = {QString(), QStringLiteral("."), QStringLiteral(".."), QStringLiteral("../x"), QStringLiteral("..\\x"),
                             QStringLiteral("/etc/x"), QStringLiteral("C:\\x"), QStringLiteral("a:stream"), QStringLiteral("NUL"),
                             QStringLiteral("con.txt"), QStringLiteral("x."), QStringLiteral("x "), QStringLiteral("a\nb"), QString(300, QLatin1Char('a'))};
    for (const QString& name : bad) {
        QTemporaryDir to;
        QString error;
        EXPECT_TRUE(FileTrial::unpack(message({QStringLiteral("ok"), name}), to.path(), &error).isEmpty()) << name.toStdString();
        EXPECT_EQ(entries(to), 0) << name.toStdString();
    }
    EXPECT_TRUE(FileTrial::safeName(QStringLiteral(".bashrc")));
    EXPECT_TRUE(FileTrial::safeName(QStringLiteral("console.log")));

    QTemporaryDir to;
    QString error;
    EXPECT_TRUE(FileTrial::unpack(message({QStringLiteral("a.txt"), QStringLiteral("A.TXT")}), to.path(), &error).isEmpty());
    EXPECT_TRUE(FileTrial::unpack(QJsonObject(), to.path(), &error).isEmpty());
    EXPECT_EQ(entries(to), 0);
}
