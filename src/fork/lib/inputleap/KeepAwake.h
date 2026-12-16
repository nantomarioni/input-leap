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

#include <chrono>

namespace inputleap {

// Keep awake (option keepAwake): input on one computer counts as presence on
// all of them. Only real input starts a notice, and nothing holds a computer
// awake between notices: once the input stops, each one goes to sleep (and
// locks) on its own schedule, counted from the last notice.
namespace keep_awake {

using Clock = std::chrono::steady_clock;

// Shortest time between two notices. Below the one minute that is the
// shortest display-sleep setting on macOS and Windows.
constexpr std::chrono::seconds kNoticeInterval{30};
// How often a client looks at its own input.
constexpr std::chrono::seconds kPollInterval{10};

// Server: lets one input event through per interval.
class NoticeThrottle {
public:
    bool pass(Clock::time_point now)
    {
        if (m_any && now - m_last < kNoticeInterval) {
            return false;
        }
        m_any = true;
        m_last = now;
        return true;
    }

private:
    bool m_any = false;
    Clock::time_point m_last;
};

// Client: whether to tell the server about input on this computer. Quiet
// while the server's own notices keep coming: it knows already.
class LocalInputReport {
public:
    void noticed(Clock::time_point now)
    {
        m_any = true;
        m_last = now;
    }

    // idle: seconds since the last input here, negative when unknown
    bool due(Clock::time_point now, double idle) const
    {
        if (idle < 0.0 || idle > std::chrono::duration<double>(kPollInterval).count()) {
            return false;
        }
        return !m_any || now - m_last >= kNoticeInterval - kPollInterval;
    }

private:
    bool m_any = false;
    Clock::time_point m_last;
};

} // namespace keep_awake
} // namespace inputleap
