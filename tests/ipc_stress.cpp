// Host-only: one producer thread and one consumer thread over a small channel.
// Run under ThreadSanitizer with `make test-sanitize`.
#include <atomic>
#include <chrono>
#include <thread>

#include "ipc/message_channel.hpp"

int main() {
    using foundation::u32;
    using foundation::u8;

    constexpr u32 messages = 200000;
    flightos::ipc::MessageChannel<4, 3> channel;
    std::atomic<bool> ok{true}, done{false};
    // Lost updates can stall either side for ever, so fail instead of hanging.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    const auto expired = [&] { return std::chrono::steady_clock::now() > deadline; };

    std::thread producer([&] {
        for (u32 i = 0; i < messages; ++i) {
            while (channel.available() == 0) {
                if (expired()) return;
                std::this_thread::yield();
            }
            u8 payload[4];
            for (unsigned b = 0; b < 4; ++b) payload[b] = static_cast<u8>(i >> (8 * b));
            if (!channel.send(1, 2, payload, sizeof(payload)).ok()) ok = false;
        }
    });

    // Third context is diagnostic-only; its samples must always be bounded.
    std::thread observer([&] {
        while (!done.load()) {
            if (channel.count() > channel.capacity() ||
                channel.available() > channel.capacity()) ok = false;
            if (expired()) return;
        }
    });
    bool in_order = true;
    for (u32 expected = 0; expected < messages;) {
        if (expired()) {
            ok = false;
            break;
        }
        flightos::ipc::MessageHeader header{};
        u8 payload[4]{};
        if (channel.receive(header, payload, sizeof(payload)) != foundation::Status::ok) {
            std::this_thread::yield();
            continue;
        }
        u32 value = 0;
        for (unsigned b = 0; b < 4; ++b) value |= static_cast<u32>(payload[b]) << (8 * b);
        if (value != expected || header.sequence != expected + 1U || header.length != 4) {
            in_order = false;
        }
        ++expected;
    }
    producer.join();
    done = true;
    observer.join();
    return ok && in_order && channel.count() == 0 && channel.dropped() == 0 ? 0 : 1;
}
