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

#include "base/EventTarget.h"
#include "io/IStream.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace inputleap {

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

} // namespace inputleap
