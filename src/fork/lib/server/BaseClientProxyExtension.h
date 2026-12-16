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

class BaseClientProxy;

class BaseClientProxyExtension {
public:
    BaseClientProxyExtension();
    virtual ~BaseClientProxyExtension();

    virtual void fork_dimScreen(bool dim);
    virtual bool fork_parseMessage(const std::uint8_t* code);
    virtual bool fork_recvUndimRequest();

    // Deliver the cursor-lock state to this screen: network clients get
    // kMsgCLockState on the wire; the primary (this machine) logs the
    // marker lines the GUI overlay router listens for.
    virtual void fork_sendLockState(bool locked);

    // Keep awake: the user is at one of the computers. The primary reports
    // it to its own system; a client is told to, if it said it can.
    void fork_userActive();

protected:
    class BaseClientProxy* host() const;

private:
    bool fork_recvUserActive();

    // Edge detection so per-switch rebroadcasts (fork_dimScreenAll runs on
    // every screen switch) don't spam the wire / the logs. -1 = unknown.
    int m_lastDimSent = -1;
    int m_lastLockSent = -1;
    bool m_keepsAwake = false;   // the client sent kMsgDUserActive
};

} // namespace inputleap
