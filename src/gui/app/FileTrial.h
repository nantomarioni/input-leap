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

#include <QJsonObject>
#include <QString>
#include <QStringList>

/* The throwaway transport of the file copy trial (docs/file-copy.md, step
 * F0): a few small files inside one message of the settings channel. The
 * real one is a connection of its own (§5.2).
 */
namespace FileTrial {

// The channel drops a message over 1 MiB, and base64 adds a third.
constexpr qint64 kMaxBytes = 512 * 1024;
constexpr int kMaxFiles = 20;

// {"files": [{"name", "data"}]}; empty, with the reason in error, when they
// cannot travel.
QJsonObject pack(const QStringList& paths, QString* error);

// Whether a name from the network can be created as is, on any system.
bool safeName(const QString& name);

// Writes the files to a new folder under `root`; their paths, or empty with
// the reason in error and nothing left behind.
QStringList unpack(const QJsonObject& message, const QString& root, QString* error);

} // namespace FileTrial
