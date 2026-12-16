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

#include "ServerProxyExtension.h"
#include "client/ServerProxy.h"
#include "client/Client.h"
#include "inputleap/protocol_types.h"
#include "inputleap/ProtocolUtil.h"
#include "base/Log.h"

namespace inputleap {

ServerProxyExtension::ServerProxyExtension() {}
ServerProxyExtension::~ServerProxyExtension() {}

ServerProxy* ServerProxyExtension::host() const {
    return static_cast<ServerProxy*>(const_cast<ServerProxyExtension*>(this));
}

bool ServerProxyExtension::fork_parseMessage(const std::uint8_t* code) {
    if (fork_discardInbound(code)) {
        return true;
    }
    if (memcmp(code, kMsgCDimScreen, 4) == 0) {
        fork_dimScreen();
        return true;
    }
    if (memcmp(code, kMsgCLockState, 4) == 0) {
        fork_recvLockState();
        return true;
    }
    if (memcmp(code, kMsgCUserActive, 4) == 0) {
        host()->m_client->fork_userActive();
        return true;
    }
    return false;
}

bool ServerProxyExtension::fork_blocksOutbound(const char* what) const {
    if (!host()->m_client->fork_isRestricted()) {
        return false;
    }
    LOG_DEBUG("restricted: not sending %s to the server", what);
    return true;
}

bool ServerProxyExtension::fork_discardInbound(const std::uint8_t* code) {
    ServerProxy* sp = host();
    if (!sp->m_client->fork_isRestricted()) {
        return false;
    }

    // a grab would empty the local clipboard, the data would replace it
    if (memcmp(code, kMsgCClipboard, 4) == 0) {
        std::uint8_t id = 0;
        std::uint32_t seq = 0;
        ProtocolUtil::readf(sp->m_stream, kMsgCClipboard + 4, &id, &seq);
        LOG_DEBUG("restricted: ignored a clipboard grab from the server");
        return true;
    }
    if (memcmp(code, kMsgDClipboard, 4) == 0) {
        std::uint8_t id = 0;
        std::uint32_t seq = 0;
        std::uint8_t mark = 0;
        std::string content;
        ProtocolUtil::readf(sp->m_stream, kMsgDClipboard + 4, &id, &seq, &mark, &content);
        LOG_DEBUG("restricted: dropped clipboard data from the server");
        return true;
    }

    if (memcmp(code, kMsgDFileTransfer, 4) == 0) {
        std::uint8_t mark = 0;
        std::string content;
        ProtocolUtil::readf(sp->m_stream, kMsgDFileTransfer + 4, &mark, &content);
        LOG_DEBUG("restricted: dropped a file chunk from the server");
        return true;
    }
    if (memcmp(code, kMsgDDragInfo, 4) == 0) {
        std::uint32_t fileNum = 0;
        std::string content;
        ProtocolUtil::readf(sp->m_stream, kMsgDDragInfo + 4, &fileNum, &content);
        LOG_DEBUG("restricted: dropped drag info from the server");
        return true;
    }
    return false;
}

void ServerProxyExtension::fork_recvLockState() {
    ServerProxy* sp = host();
    std::int8_t locked;
    ProtocolUtil::readf(sp->m_stream, kMsgCLockState + 4, &locked);

    // Marker lines for the GUI overlay router — keep in sync with
    // BaseClientProxyExtension and src/fork/gui/NotificationRouter.cpp.
    if (locked != 0) {
        LOG_NOTE("fork: cursor locked to another screen");
    } else {
        LOG_NOTE("fork: cursor lock released");
    }
}

void ServerProxyExtension::fork_dimScreen() {
    ServerProxy* sp = host();
    // parse
    std::int8_t dim;
    ProtocolUtil::readf(sp->m_stream, kMsgCDimScreen + 4, &dim);

    // forward as a command so forked client extensions can handle it
    sp->m_client->fork_dimScreen(dim != 0);
}

} // namespace inputleap
