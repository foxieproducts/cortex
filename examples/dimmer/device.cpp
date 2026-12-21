// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include <cerrno>
#include <charconv>
#include <cstring>
#include <stdexcept>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

#include "fxc/byte_order.hpp"
#include "fxc/connection_session_codec.hpp"
#include "fxc/ordered_receive_window.hpp"
#include "fxc/setting_descriptor.hpp"

namespace wire = fxc::connection_session_codec;
using Window = fxc::OrderedReceiveWindow<2, 20>;
enum Group : uint8_t { Light, Internal };
constexpr fxc::SettingDescriptor level{
    "level", fxc::SettingType::UInt32, Group::Light, 50, nullptr, 0, 100,
    nullptr, 0, "Brightness (%)", fxc::VISIBLE_TO_APP | fxc::PERSISTED};

// The simulator publishes a complete record only after the replacement succeeds.
// Production platforms supply their own durability and power-loss guarantees.
struct Store {
    std::string path;
    uint32_t revision = 1;
    uint32_t value = level.defaultUint;
    bool failNext = false;

    bool load() {
        std::ifstream in(path);
        if (!in) return errno == ENOENT;
        if (!(in >> revision >> value) || revision == 0 || revision > wire::LAST_SEQUENCE ||
            !level.AcceptsNumber(value)) return false;
        in >> std::ws;
        return in.eof();
    }

    bool save(uint32_t next) {
        if (revision == wire::LAST_SEQUENCE) return false;
        const std::string pending = path + ".tmp";
        std::ofstream out(pending, std::ios::trunc);
        out << revision + 1 << ' ' << next << '\n';
        out.close();
        const bool ok = out && !failNext && std::rename(pending.c_str(), path.c_str()) == 0;
        failNext = false;
        if (!ok) {
            std::remove(pending.c_str());
            return false;
        }
        ++revision;
        value = next;
        return true;
    }
};

std::string encode(wire::Header header, fxc::ConstByteSpan body) {
    uint8_t bytes[20];
    size_t length;
    if (wire::Codec::Encode({header, body}, bytes, length) != wire::Error::None)
        throw std::logic_error("invalid device response");
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (size_t i = 0; i < length; ++i) {
        result += hex[bytes[i] >> 4];
        result += hex[bytes[i] & 15];
    }
    return result;
}

struct Dimmer {
    Store store;
    Window window;
    uint32_t token = 0;

    std::string state() const {
        const uint8_t body[]{uint8_t(level.min), uint8_t(level.max),
                             uint8_t(level.defaultUint), uint8_t(store.value)};
        return encode({wire::Kind::State, 1, token, store.revision}, body);
    }

    std::string feedback() const {
        Window::Progress progress;
        if (!window.ReadProgress(token, progress)) return "disconnected";
        uint8_t body[10];
        fxc::WriteU32LE(progress.confirmedThrough, body);
        fxc::WriteU32LE(progress.grantThrough, body + 4);
        const auto shift = progress.terminalThrough - progress.confirmedThrough;
        fxc::WriteU16LE(uint16_t(progress.receivedBits >> shift), body + 8);
        auto result = encode({wire::Kind::Control, uint8_t(wire::Control::Progress),
                              token, progress.terminalThrough}, body);
        for (auto seq = progress.confirmedThrough + 1; seq <= progress.terminalThrough; ++seq) {
            Window::Outcome outcome;
            if (!window.ReadOutcome(token, seq, outcome)) throw std::logic_error("missing outcome");
            uint8_t data[3]{uint8_t(outcome.disposition)};
            fxc::WriteU16LE(outcome.reason, data + 1);
            result += " " + encode({wire::Kind::Control, uint8_t(wire::Control::Outcome),
                                    token, seq}, data);
        }
        return result + " " + state();
    }

    std::string receive(fxc::ConstByteSpan bytes) {
        wire::PacketView packet;
        if (wire::Codec::Decode(bytes, packet, 20) != wire::Error::None) return "malformed";
        const auto& header = packet.header;
        if (!token || header.token != token) return "stale";
        if (header.kind == wire::Kind::Control && header.code == uint8_t(wire::Control::Confirm)) {
            if (window.ConfirmThrough(token, header.sequence) == Window::Result::InvalidReceipt)
                return "bad-receipt";
            return feedback();
        }
        if (header.kind != wire::Kind::Ordered) return "unsupported";
        switch (window.Ingress(token, header.sequence, bytes)) {
        case Window::Result::Duplicate:
        case Window::Result::AlreadyConfirmed: return feedback();
        case Window::Result::ChangedDuplicate: return "conflict";
        case Window::Result::OutsideWindow: return "full";
        case Window::Result::Ok: break;
        default: return "invalid";
        }
        Window::Command command;
        while (window.BeginNext(token, command) == Window::Result::Ok) {
            wire::PacketView next;
            if (wire::Codec::Decode(command.payload, next, 20) != wire::Error::None)
                throw std::logic_error("corrupt retained packet");
            Window::Outcome outcome;
            if (next.header.code != 1 || next.body.Size() != 1 || !level.AcceptsNumber(next.body[0]))
                outcome = {Window::Disposition::Rejected, 1};
            else if (!store.save(next.body[0]))
                outcome = {Window::Disposition::Rejected, 2};
            if (window.Complete(token, command.sequence, outcome) != Window::Result::Ok)
                throw std::logic_error("completion refused");
        }
        return feedback();
    }

    // Discovery, link changes and fault injection belong to the host transport.
    std::string exchange(const std::string& line) {
        if (line == "discover") return "dimmer-v1 level";
        if (line == "connect") {
            if (token || (nextToken & 0xffffU) == 0xffffU) return "refused";
            if (!window.Start(++nextToken)) return "refused";
            token = nextToken;
            return feedback();
        }
        if (line == "disconnect") {
            window.Retire(token);
            token = 0;
            return "disconnected";
        }
        if (line == "fail-save") {
            store.failNext = true;
            return "armed";
        }
        if (line == "status") return "revision " + std::to_string(store.revision);
        if (line.size() > 40 || line.size() % 2) return "malformed";
        uint8_t bytes[20]{};
        const std::string digits = "0123456789abcdef";
        for (size_t i = 0; i < line.size(); ++i) {
            const auto digit = digits.find(line[i]);
            if (digit == std::string::npos) return "malformed";
            bytes[i / 2] = uint8_t(bytes[i / 2] * 16 + digit);
        }
        return receive({bytes, line.size() / 2});
    }
    uint32_t nextToken = 0;
};

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    // The simulator supplies a distinct epoch for each process it starts.
    // A product must supply fresh stream identities across boots.
    uint16_t epoch = 0;
    const auto end = argv[2] + std::strlen(argv[2]);
    const auto parsed = std::from_chars(argv[2], end, epoch);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !epoch) return 1;
    Dimmer device;
    device.nextToken = uint32_t(epoch) << 16;
    device.store.path = argv[1];
    if (!device.store.load()) {
        std::cerr << "Invalid dimmer store. Original file preserved.\n";
        return 2;
    }
    std::string line;
    while (std::getline(std::cin, line)) std::cout << device.exchange(line) << std::endl;
}
