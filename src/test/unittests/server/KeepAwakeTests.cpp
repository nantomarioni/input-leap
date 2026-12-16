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
#include "inputleap/KeepAwake.h"
#include "inputleap/ServerArgs.h"
#include "inputleap/option_types.h"
#include "inputleap/protocol_types.h"
#include "net/IDataSocket.h"
#include "net/IListenSocket.h"
#include "net/ISocketFactory.h"
#include "server/ClientConnectionByStream.h"
#include "server/ClientProxy1_6.h"
#include "server/Config.h"
#include "server/PrimaryClient.h"
#include "server/Server.h"
#include "test/mock/inputleap/MockEventQueue.h"
#include "test/mock/inputleap/MockScreen.h"
#include "test/mock/io/FakeStream.h"

#include <gtest/gtest.h>

#include <memory>
#include <sstream>

namespace inputleap {

namespace {

using ::testing::NiceMock;
using keep_awake::Clock;
using std::chrono::seconds;

const std::uint8_t* code(const char* message)
{
    return reinterpret_cast<const std::uint8_t*>(message);
}

class AwakeScreen : public NiceMock<MockScreen> {
public:
    void fork_declareUserActivity() override { ++declared; }
    double fork_getLocalIdleSeconds() const override { return idle; }

    int declared = 0;
    double idle = 1000.0;
};

// The server's own computer, without a platform screen behind it.
class AwakePrimary : public PrimaryClient {
public:
    explicit AwakePrimary(Screen* screen) : PrimaryClient("server", screen) {}
    const EventTarget* get_event_target() const override { return &m_target; }
    void getShape(std::int32_t& x, std::int32_t& y, std::int32_t& w, std::int32_t& h) const override
    { x = y = 0; w = 1920; h = 1080; }
    void getCursorPos(std::int32_t& x, std::int32_t& y) const override { x = y = 10; }
    void reconfigure(std::uint32_t) override {}
    void resetOptions() override {}
    void setOptions(const OptionsList&) override {}
    void enable() override {}
    void disable() override {}
    KeyModifierMask getToggleMask() const override { return 0; }
    std::uint32_t registerHotKey(KeyID, KeyModifierMask) override { return 1; }
    void unregisterHotKey(std::uint32_t) override {}

private:
    EventTarget m_target;
};

class KeepAwakeServerTests : public ::testing::Test {
protected:
    void start(bool on)
    {
        m_config.addScreen("server");
        m_config.addScreen("mac");
        m_config.addOption("", kOptionKeepAwake, on ? 1 : 0);
        m_config.addOption("", kOptionScreenDimmingEnabled, 0);
        m_server = std::make_unique<Server>(m_config, &m_primary, &m_screen, &m_events, m_args);

        auto stream = std::make_unique<FakeStream>();
        m_stream = stream.get();
        m_mac = new ClientProxy1_6("mac", std::make_unique<ClientConnectionByStream>(std::move(stream)),
                                   m_server.get(), &m_events);
        m_server->adoptClient(m_mac);
        m_stream->written.clear();
    }

    bool receive(char active)
    {
        m_stream->input = std::string(1, active);
        return m_mac->fork_parseMessage(code("DUAC"));
    }

    NiceMock<MockEventQueue> m_events;
    AwakeScreen m_screen;
    AwakePrimary m_primary{&m_screen};
    Config m_config;
    ServerArgs m_args;
    std::unique_ptr<Server> m_server;
    ClientProxy1_6* m_mac = nullptr;   // the server owns it
    FakeStream* m_stream = nullptr;
};

class NoSockets : public ISocketFactory {
public:
    std::unique_ptr<IDataSocket> create(IArchNetwork::EAddressFamily,
                                        ConnectionSecurityLevel) const override { return nullptr; }
    std::unique_ptr<IListenSocket> create_listen(IArchNetwork::EAddressFamily,
                                                 ConnectionSecurityLevel) const override { return nullptr; }
};

} // namespace

TEST(KeepAwake, throttleLetsOneEventThroughPerInterval)
{
    keep_awake::NoticeThrottle throttle;
    const Clock::time_point t0{};
    EXPECT_TRUE(throttle.pass(t0));
    EXPECT_FALSE(throttle.pass(t0 + seconds(29)));
    EXPECT_TRUE(throttle.pass(t0 + seconds(30)));
    EXPECT_FALSE(throttle.pass(t0 + seconds(31)));
}

TEST(KeepAwake, clientReportsOnlyItsOwnFreshInput)
{
    keep_awake::LocalInputReport report;
    const Clock::time_point t0{};
    EXPECT_FALSE(report.due(t0, -1.0));    // the platform cannot tell
    EXPECT_FALSE(report.due(t0, 11.0));    // nothing since the last look
    EXPECT_TRUE(report.due(t0, 2.0));

    report.noticed(t0);
    EXPECT_FALSE(report.due(t0 + seconds(10), 2.0));   // the server knows
    EXPECT_TRUE(report.due(t0 + seconds(20), 2.0));
}

TEST_F(KeepAwakeServerTests, inputReachesEveryComputerOncePerInterval)
{
    start(true);
    ASSERT_TRUE(receive(0));   // the client can keep awake; not input by itself
    EXPECT_EQ(m_screen.declared, 0);

    const Clock::time_point t0 = Clock::now();
    m_server->fork_userActive(t0);
    m_server->fork_userActive(t0 + seconds(5));
    EXPECT_EQ(m_screen.declared, 1);
    EXPECT_EQ(m_stream->written.substr(m_stream->written.size() - 4), "CUAC");

    m_stream->written.clear();
    m_server->fork_userActive(t0 + seconds(30));
    EXPECT_EQ(m_screen.declared, 2);
    EXPECT_FALSE(m_stream->written.empty());
}

TEST_F(KeepAwakeServerTests, inputOnAClientCountsForAll)
{
    start(true);
    ASSERT_TRUE(receive(1));
    EXPECT_EQ(m_screen.declared, 1);
    EXPECT_NE(m_stream->written.find("CUAC"), std::string::npos);
}

TEST_F(KeepAwakeServerTests, aClientThatDidNotSayItCanIsLeftAlone)
{
    // an older client drops the connection on a message it does not know
    start(true);
    m_server->fork_userActive();
    EXPECT_EQ(m_screen.declared, 1);
    EXPECT_TRUE(m_stream->written.empty());
}

TEST_F(KeepAwakeServerTests, nothingHappensWhenOff)
{
    start(false);
    ASSERT_TRUE(receive(1));
    EXPECT_EQ(m_screen.declared, 0);
    EXPECT_TRUE(m_stream->written.empty());
}

TEST_F(KeepAwakeServerTests, aTruncatedReportIsRefused)
{
    start(true);
    EXPECT_FALSE(m_mac->fork_parseMessage(code("DUAC")));
}

TEST(KeepAwake, configurationKeepsTheOption)
{
    Config config;
    std::istringstream in("section: screens\n\tserver:\nend\nsection: options\n\tkeepAwake = true\nend\n");
    in >> config;
    ASSERT_NE(config.getOptions(""), nullptr);
    EXPECT_EQ(config.getOptions("")->at(kOptionKeepAwake), 1);

    std::ostringstream out;
    out << config;
    EXPECT_NE(out.str().find("keepAwake = true"), std::string::npos);
}

TEST(KeepAwake, clientTellsItsSystemWhenTheServerSaysSo)
{
    NiceMock<MockEventQueue> events;
    AwakeScreen screen;
    auto* factory = new NoSockets;
    {
        Client client(&events, "mac", NetworkAddress(), factory, &screen, ClientArgs());
        client.m_mock = true;   // nothing connected to clean up
        FakeStream stream;
        ServerProxy proxy(&client, &stream, &events);
        EXPECT_TRUE(proxy.fork_parseMessage(code("CUAC")));
        EXPECT_EQ(screen.declared, 1);
    }
    delete factory;   // Client does not own it with m_mock
}

} // namespace inputleap
