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

#include "ClientExtension.h"
#include "client/Client.h"
#include "inputleap/Screen.h"
#include "inputleap/ProtocolUtil.h"
#include "inputleap/protocol_types.h"
#include "base/IEventQueue.h"
#include "base/EventQueueTimer.h"
#include "base/EventTypes.h"
#include "base/Log.h"

namespace inputleap {

namespace {
// Poll cadence while dimmed; anything under this is "input just happened".
const double kPollIntervalSeconds = 0.5;
// Ignore input during the first moment after dimming: the dim itself (and
// any in-flight injected events from the switch away) must not re-trigger.
const std::chrono::milliseconds kDimDebounce{1200};
// Minimum spacing between undim requests (server may be slow to react).
const std::chrono::seconds kRequestCooldown{3};
} // namespace

ClientExtension::ClientExtension() :
    m_isDimmed(false),
    m_pollerEvents(nullptr),
    m_pollerTimer(nullptr)
{
}

ClientExtension::~ClientExtension() {
    // Client subobject is already destroyed here — must not call host().
    // both only use their stored events pointer.
    stopUndimPoller();
    stopActivityPoller();
}

Client* ClientExtension::host() const {
    return static_cast<Client*>(const_cast<ClientExtension*>(this));
}

void ClientExtension::fork_dimScreen(bool dim) {
    Client* c = host();
    if (!c) return;
    if (c->m_screen) c->m_screen->fork_dimScreen(dim);

    if (dim && !m_isDimmed) {
        // Marker lines consumed by the GUI overlay router — keep the text
        // stable (src/fork/gui/NotificationRouter.cpp).
        LOG_NOTE("fork: screen dimmed");
        m_dimmedAt = std::chrono::steady_clock::now();
        m_unansweredRequests = 0;
        startUndimPoller();
    }
    else if (!dim && m_isDimmed) {
        LOG_NOTE("fork: screen restored");
        m_unansweredRequests = 0;
        stopUndimPoller();
    }
    m_isDimmed = dim;
}

bool ClientExtension::fork_isRestricted() const {
    return host()->m_args.m_restricted;
}

bool ClientExtension::fork_sharesClipboard() const {
    return host()->m_enableClipboard;
}

void ClientExtension::fork_applyRestrictions() {
    if (!fork_isRestricted()) return;

    Client* c = host();
    if (c->m_enableClipboard) {
        LOG_NOTE("restricted: clipboard sharing is off, no clipboard or files "
                 "cross between this computer and the server");
    }
    c->m_enableClipboard = false;
}

void ClientExtension::fork_setOptions(const OptionsList& options) {
    // every set is complete: an option that is missing is off
    bool on = false;
    for (std::size_t i = 0; i + 1 < options.size(); i += 2) {
        if (options[i] == kOptionKeepAwake) {
            on = options[i + 1] != 0;
        }
    }
    if (!on) {
        stopActivityPoller();
        return;
    }

    Client* c = host();
    if (c->m_stream != nullptr) {
        ProtocolUtil::writef(c->m_stream, kMsgDUserActive, 0);
    }
    if (m_activityTimer == nullptr && c->m_screen->fork_getLocalIdleSeconds() >= 0.0) {
        m_activityEvents = c->m_events;
        m_activityTimer = m_activityEvents->newTimer(
            std::chrono::duration<double>(keep_awake::kPollInterval).count(), nullptr);
        m_activityEvents->add_handler(EventType::TIMER, m_activityTimer,
                                      [this](const auto&){ fork_reportLocalInput(); });
    }
}

void ClientExtension::stopActivityPoller() {
    if (m_activityTimer == nullptr) return;
    m_activityEvents->remove_handler(EventType::TIMER, m_activityTimer);
    m_activityEvents->deleteTimer(m_activityTimer);
    m_activityTimer = nullptr;
    m_activityEvents = nullptr;
}

void ClientExtension::fork_userActive(keep_awake::Clock::time_point now) {
    LOG_DEBUG1("keep awake: the user is at one of the computers");
    m_inputReport.noticed(now);
    host()->m_screen->fork_declareUserActivity();
}

void ClientExtension::fork_reportLocalInput(keep_awake::Clock::time_point now) {
    Client* c = host();
    if (c->m_stream == nullptr || !c->m_ready) return;

    if (m_inputReport.due(now, c->m_screen->fork_getLocalIdleSeconds())) {
        ProtocolUtil::writef(c->m_stream, kMsgDUserActive, 1);
    }
}

void ClientExtension::startUndimPoller() {
    if (m_pollerTimer != nullptr) return;

    Client* c = host();
    if (!c || c->m_events == nullptr || c->m_screen == nullptr) return;

    // Only poll when the platform can answer the idle query at all.
    if (c->m_screen->fork_getLocalIdleSeconds() < 0.0) {
        LOG_DEBUG("fork: undim-on-touch unsupported on this platform, poller not started");
        return;
    }

    m_pollerEvents = c->m_events;
    m_pollerTimer = m_pollerEvents->newTimer(kPollIntervalSeconds, nullptr);
    m_pollerEvents->add_handler(EventType::TIMER, m_pollerTimer,
                                [this](const auto&){ pollLocalInput(); });
    LOG_DEBUG("fork: undim-on-touch poller started");
}

void ClientExtension::stopUndimPoller() {
    if (m_pollerTimer == nullptr) return;
    m_pollerEvents->remove_handler(EventType::TIMER, m_pollerTimer);
    m_pollerEvents->deleteTimer(m_pollerTimer);
    m_pollerTimer = nullptr;
    m_pollerEvents = nullptr;
    LOG_DEBUG("fork: undim-on-touch poller stopped");
}

void ClientExtension::pollLocalInput() {
    Client* c = host();
    if (!c || c->m_screen == nullptr || !m_isDimmed) return;

    const auto now = std::chrono::steady_clock::now();
    if (now - m_dimmedAt < kDimDebounce) {
        return; // settle period right after dimming
    }

    const double idle = c->m_screen->fork_getLocalIdleSeconds();
    if (idle < 0.0 || idle > kPollIntervalSeconds) {
        return; // no fresh physical input
    }

    if (now - m_lastUndimRequest < kRequestCooldown) {
        return;
    }
    m_lastUndimRequest = now;
    sendUndimRequest();
}

void ClientExtension::sendUndimRequest() {
    Client* c = host();
    if (!c || c->m_stream == nullptr || !c->m_ready) return;

    // NOTE level so it shows in the app's log window, not only the fork file.
    LOG_NOTE("fork: local input detected while dimmed - requesting undim");
    ProtocolUtil::writef(c->m_stream, kMsgDUndimRequest);

    // Undim normally lands well within one cooldown period. Repeated sends
    // without an undim mean the server is refusing/ignoring the switch —
    // surface it once per dim episode (overlay router picks this up).
    ++m_unansweredRequests;
    if (m_unansweredRequests == 2) {
        LOG_WARN("fork: undim requests not honored - cursor may be locked to another screen");
    }
}

} // namespace inputleap
