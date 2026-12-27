// Host-only: one producer, one consumer and one diagnostic observer.
// Run under ThreadSanitizer with `make test-sanitize`.
#include <atomic>
#include <chrono>
#include <thread>

#include "ipc/message_channel.hpp"

static bool stress(bool retry) {
    using foundation::u32;
    using foundation::u64;
    using foundation::u8;
    using foundation::Status;

    constexpr u32 messages = 200000;
    flightos::ipc::MessageChannel<4, 3> channel;
    std::atomic<bool> ok{true}, done{false}, ready{!retry};
    // Producer-owned; read by the main thread only after join().
    u64 refusals = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    const auto expired = [&] { return std::chrono::steady_clock::now() > deadline; };

    std::thread producer([&] {
        for (u32 i = 0; i < messages; ++i) {
            u8 payload[4];
            for (unsigned b = 0; b < 4; ++b) payload[b] = static_cast<u8>(i >> (8 * b));
            for (;;) {
                if (expired() || !ok.load()) {
                    ok = false;
                    return;
                }
                if (!retry && channel.available() == 0) {
                    std::this_thread::yield();
                    continue;
                }
                const auto result = channel.send(1, 2, payload, sizeof(payload));
                if (result.ok()) {
                    if (result.value != i + 1U) ok = false;
                    break;
                }
                if (!retry || result.status != Status::insufficient_space) {
                    ok = false;
                    return;
                }
                ++refusals;
                // The consumer waits for the first actual rejection in retry
                // mode, guaranteeing that the full-ring path is exercised.
                ready = true;
                std::this_thread::yield();
            }
        }
    });

    std::thread observer([&] {
        u64 previous = 0;
        while (!done.load()) {
            const auto rejected = channel.rejected();
            if (channel.count() > channel.capacity() ||
                channel.available() > channel.capacity() ||
                rejected < previous || channel.dropped() != 0) ok = false;
            previous = rejected;
            if (expired()) return;
            // Let the producer and consumer run when cores are scarce.
            std::this_thread::yield();
        }
    });
    while (!ready.load() && ok.load() && !expired()) std::this_thread::yield();
    u32 expected = 0;
    while (expected < messages && ok.load() && !expired()) {
        flightos::ipc::MessageHeader header{};
        u8 payload[4]{};
        const auto status = channel.receive(header, payload, sizeof(payload));
        if (status == Status::out_of_range) {
            std::this_thread::yield();
            continue;
        }
        if (status != Status::ok) {
            ok = false;
            break;
        }
        u32 value = 0;
        for (unsigned b = 0; b < 4; ++b) value |= static_cast<u32>(payload[b]) << (8 * b);
        if (value != expected || header.sequence != expected + 1U ||
            header.length != 4 || header.sender != 1 || header.tag != 2) ok = false;
        ++expected;
    }
    if (expected != messages) ok = false;
    producer.join();
    done = true;
    observer.join();
    return ok && expected == messages && channel.count() == 0 &&
           channel.dropped() == 0 && channel.rejected() == refusals &&
           (retry ? refusals > 0 : refusals == 0);
}

int main() {
    return stress(false) && stress(true) ? 0 : 1;
}
