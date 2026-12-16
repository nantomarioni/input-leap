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

namespace inputleap {

class Screen;

class ScreenExtension {
public:
    ScreenExtension();
    virtual ~ScreenExtension();

    // default implementation to not break tests
    // platform-specific implementation should override this
    virtual void fork_dimScreen(bool dim);

    // Seconds since the last physical input on this machine (negative when
    // unsupported by the platform); forwarded to the platform screen.
    virtual double fork_getLocalIdleSeconds() const;

    virtual void fork_declareUserActivity();

protected:

    class Screen* host() const;

};

} // namespace inputleap
