/*  InputLeap (nantomarioni fork) -- mouse and keyboard sharing utility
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

#include <string>

namespace inputleap {

class ServerProxy;

class ServerProxyExtension {
public:
    ServerProxyExtension();
    virtual ~ServerProxyExtension();

    virtual bool fork_parseMessage(const std::uint8_t* code);
    virtual void fork_dimScreen();
    virtual void fork_recvLockState();

    // Restricted client: true (and logged) when \p what must not be sent.
    // Called right before each outbound clipboard or file write.
    bool fork_blocksOutbound(const char* what) const;

protected:
    ServerProxy* host() const;

private:
    // Restricted client: reads an incoming clipboard (grab or data), file
    // chunk or drag info off the stream and drops it, so nothing from the
    // server lands on this computer either.
    bool fork_discardInbound(const std::uint8_t* code);
};

} // namespace inputleap
