#pragma once
#include "protocol/offline_frame.hpp"

namespace landos {

// Read-only offline archive consumer. One instance per archive stream.
// No transport, session discovery, or network I/O is performed here.
template<auto Lookup = flightos::diagnostics::lookup_field>
class OfflineArchiveReader {
    using Receiver = flightos::comms::Receiver<Lookup>;
    Receiver receiver_;
    constexpr explicit OfflineArchiveReader(Receiver receiver) noexcept
        : receiver_(receiver) {}
public:
    constexpr explicit OfflineArchiveReader(foundation::u32 first_expected = 1) noexcept
        : receiver_(first_expected, flightos::comms::UnknownFieldPolicy::skip) {}

    static constexpr OfflineArchiveReader late_join() noexcept {
        return OfflineArchiveReader{
            Receiver::late_join(flightos::comms::UnknownFieldPolicy::skip)};
    }

    // Only accepted/gap populate out. All other results leave it unchanged.
    constexpr flightos::comms::Delivery read(const foundation::u8* bytes,
        foundation::usize size, flightos::diagnostics::OfflineRecord& out) noexcept {
        return receiver_.receive(bytes, size, out);
    }
};

}
