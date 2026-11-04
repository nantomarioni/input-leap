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

#include "client/Client.h"
#include "client/ServerProxy.h"
#include "inputleap/ClientArgs.h"
#include "inputleap/Clipboard.h"
#include "inputleap/FileChunk.h"
#include "inputleap/option_types.h"
#include "inputleap/protocol_types.h"
#include "io/IStream.h"
#include "net/ISocketFactory.h"
#include "test/mock/inputleap/MockEventQueue.h"
#include "test/mock/inputleap/MockScreen.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <memory>

namespace inputleap {

namespace {

using ::testing::NiceMock;

class NoSocketFactory : public ISocketFactory {
public:
    std::unique_ptr<IDataSocket> create(IArchNetwork::EAddressFamily,
                                        ConnectionSecurityLevel) const override { return nullptr; }
    std::unique_ptr<IListenSocket> create_listen(IArchNetwork::EAddressFamily,
                                                 ConnectionSecurityLevel) const override { return nullptr; }
};

// Records what would go on the wire, and serves canned bytes to read.
class FakeStream : public IStream, public EventTarget {
public:
    void close() override {}
    std::uint32_t read(void* buffer, std::uint32_t n) override {
        const std::uint32_t count = std::min<std::uint32_t>(n, static_cast<std::uint32_t>(input.size()));
        std::memcpy(buffer, input.data(), count);
        input.erase(0, count);
        return count;
    }
    void write(const void* buffer, std::uint32_t n) override {
        written.append(static_cast<const char*>(buffer), n);
    }
    void flush() override {}
    void shutdownInput() override {}
    void shutdownOutput() override {}
    const EventTarget* get_event_target() const override { return this; }
    bool isReady() const override { return !input.empty(); }
    std::uint32_t getSize() const override { return static_cast<std::uint32_t>(input.size()); }

    std::string input;
    std::string written;
};

std::string be32(std::uint32_t v)
{
    std::string s(4, '\0');
    s[0] = static_cast<char>(v >> 24);
    s[1] = static_cast<char>(v >> 16);
    s[2] = static_cast<char>(v >> 8);
    s[3] = static_cast<char>(v);
    return s;
}

class RestrictedClientTests : public ::testing::Test {
protected:
    std::unique_ptr<Client> makeClient(bool restricted)
    {
        ClientArgs args;
        args.m_restricted = restricted;
        auto client = std::make_unique<Client>(&m_events, "sensitive", NetworkAddress(),
                                               m_factory, &m_screen, args);
        client->m_mock = true;   // nothing connected to clean up
        return client;
    }

    void TearDown() override { delete m_factory; }

    NiceMock<MockEventQueue> m_events;
    NiceMock<MockScreen> m_screen;
    NoSocketFactory* m_factory = new NoSocketFactory;   // Client does not own it with m_mock
};

} // namespace

TEST_F(RestrictedClientTests, clipboardIsOffFromTheStart)
{
    EXPECT_TRUE(makeClient(false)->fork_sharesClipboard());
    EXPECT_FALSE(makeClient(true)->fork_sharesClipboard());
}

TEST_F(RestrictedClientTests, serverCannotTurnClipboardBackOn)
{
    auto client = makeClient(true);
    client->setOptions({kOptionClipboardSharing, 1, kOptionClipboardSharingSize, 1000});
    EXPECT_FALSE(client->fork_sharesClipboard());
    EXPECT_EQ(client->getMaximumClipboardSize(), 1000u);
}

TEST_F(RestrictedClientTests, unrestrictedClientReadsEveryOption)
{
    // the clipboard option used to end the loop and drop what followed it
    auto client = makeClient(false);
    client->setOptions({kOptionClipboardSharing, 1, kOptionClipboardSharingSize, 1000});
    EXPECT_TRUE(client->fork_sharesClipboard());
    EXPECT_EQ(client->getMaximumClipboardSize(), 1000u);
}

TEST_F(RestrictedClientTests, nothingOutboundReachesTheWire)
{
    auto client = makeClient(true);
    FakeStream stream;
    ServerProxy proxy(client.get(), &stream, &m_events);

    Clipboard clipboard;
    clipboard.open(0);
    clipboard.add(IClipboard::kText, "secret");
    clipboard.close();

    EXPECT_FALSE(proxy.onGrabClipboard(kClipboardClipboard));
    proxy.onClipboardChanged(kClipboardClipboard, &clipboard);
    FileChunk chunk;
    chunk.mark_ = kDataChunk;
    chunk.data_ = "secret";
    proxy.file_chunk_sending(chunk);
    proxy.sendDragInfo(1, "secret.txt", 10);

    EXPECT_TRUE(stream.written.empty());
}

TEST_F(RestrictedClientTests, unrestrictedClientStillSendsItsClipboardGrab)
{
    auto client = makeClient(false);
    FakeStream stream;
    ServerProxy proxy(client.get(), &stream, &m_events);

    EXPECT_TRUE(proxy.onGrabClipboard(kClipboardClipboard));
    EXPECT_EQ(stream.written.compare(0, 4, "CCLP"), 0);
}

TEST_F(RestrictedClientTests, incomingFilesAreReadAndDropped)
{
    auto client = makeClient(true);
    FakeStream stream;
    ServerProxy proxy(client.get(), &stream, &m_events);

    // the bodies following each 4-byte code, which the parser already read
    stream.input = std::string(1, static_cast<char>(kDataChunk)) + be32(6) + "secret";
    EXPECT_TRUE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("DFTR")));
    EXPECT_TRUE(stream.input.empty());

    stream.input = std::string("\0\1", 2) + be32(10) + "secret.txt";
    EXPECT_TRUE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("DDRG")));
    EXPECT_TRUE(stream.input.empty());

    EXPECT_TRUE(client->getReceivedFileData().empty());
    EXPECT_TRUE(client->getDragFileList().empty());
}

TEST_F(RestrictedClientTests, unrestrictedClientLeavesFilesToTheCore)
{
    auto client = makeClient(false);
    FakeStream stream;
    ServerProxy proxy(client.get(), &stream, &m_events);

    EXPECT_FALSE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("DFTR")));
}

TEST_F(RestrictedClientTests, incomingClipboardIsReadAndDropped)
{
    // the mock screen has no platform clipboard: forwarding either message
    // to it would crash, so passing means neither reached it
    auto client = makeClient(true);
    FakeStream stream;
    ServerProxy proxy(client.get(), &stream, &m_events);

    stream.input = std::string(1, '\0') + be32(7);
    EXPECT_TRUE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("CCLP")));
    EXPECT_TRUE(stream.input.empty());

    stream.input = std::string(1, '\0') + be32(7) + std::string(1, static_cast<char>(kDataChunk))
                   + be32(6) + "pasted";
    EXPECT_TRUE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("DCLP")));
    EXPECT_TRUE(stream.input.empty());
}

TEST_F(RestrictedClientTests, unrestrictedClientLeavesClipboardToTheCore)
{
    auto client = makeClient(false);
    FakeStream stream;
    ServerProxy proxy(client.get(), &stream, &m_events);

    EXPECT_FALSE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("CCLP")));
    EXPECT_FALSE(proxy.fork_parseMessage(reinterpret_cast<const std::uint8_t*>("DCLP")));
}

} // namespace inputleap
