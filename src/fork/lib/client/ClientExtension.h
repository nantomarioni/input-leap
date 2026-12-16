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

#include "../inputleap/KeepAwake.h"
#include "inputleap/option_types.h"

#include <chrono>
#include <string>

namespace inputleap {

class Client;
class IEventQueue;
class EventQueueTimer;

class ClientExtension {
public:
    ClientExtension();
    virtual ~ClientExtension();

    virtual void fork_dimScreen(bool dim);

    // Restricted client (--restricted): no clipboard or files cross between
    // this computer and the server, either way. The client enforces it on
    // itself, whatever options the server sends; ServerProxyExtension is the
    // gate on the wire.
    bool fork_isRestricted() const;

    // Whether the client currently sends its clipboard to the server.
    bool fork_sharesClipboard() const;

    // Turns clipboard sharing off again when restricted. Called once the
    // client is built and after every option set from the server.
    void fork_applyRestrictions();

    // Keep awake: turned on and off by the server's options. While on, input
    // on this computer is reported to the server, which tells the others.
    void fork_setOptions(const OptionsList& options);

    // Keep awake: the server says the user is at one of the computers.
    void fork_userActive(keep_awake::Clock::time_point now = keep_awake::Clock::now());

    void fork_reportLocalInput(keep_awake::Clock::time_point now = keep_awake::Clock::now());

protected:
    class Client* host() const;

private:
    // Undim-on-touch: while dimmed, poll the platform's physical-input idle
    // time; local activity sends kMsgDUndimRequest so the server switches
    // the active screen here (which undims us).
    void startUndimPoller();
    void stopUndimPoller();
    void pollLocalInput();
    void sendUndimRequest();

    void stopActivityPoller();

    bool m_isDimmed;
    int m_unansweredRequests = 0;

    IEventQueue* m_pollerEvents;      // events queue the poller registered with
    EventQueueTimer* m_pollerTimer;
    std::chrono::steady_clock::time_point m_dimmedAt;
    std::chrono::steady_clock::time_point m_lastUndimRequest;

    IEventQueue* m_activityEvents = nullptr;
    EventQueueTimer* m_activityTimer = nullptr;
    keep_awake::LocalInputReport m_inputReport;
};

} // namespace inputleap
