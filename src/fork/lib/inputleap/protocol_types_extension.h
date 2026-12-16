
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

// screen dimming:  primary -> secondary
// instructs the secondary screen to dim ($1 == 1) or restore ($1 == 0) its brightness.
// used for automatically dimming inactive screens when switching between computers.
extern const char*        kMsgCDimScreen;

// undim request:  secondary -> primary
// sent by secondary when local input is detected on a dimmed screen.
// requests the primary to undim this client.
extern const char*        kMsgDUndimRequest;

// cursor lock state:  primary -> secondary
// $1 = 1 when the cursor is locked to some *other* screen (this client is
// unreachable), 0 when the lock is released. Drives the client-side
// "cursor locked elsewhere" overlay.
extern const char*        kMsgCLockState;

// user active:  secondary -> primary
// keep awake. $1 = 1: there was input on the secondary itself. $1 = 0: sent
// once after the options turn keep awake on, to say the secondary understands
// kMsgCUserActive. A server without the option never turns it on, so it never
// gets this message.
extern const char*        kMsgDUserActive;

// user active:  primary -> secondary
// keep awake: the user is at one of the computers, so the secondary reports
// activity to its system. Only sent to a secondary that sent kMsgDUserActive.
extern const char*        kMsgCUserActive;

} // namespace inputleap
