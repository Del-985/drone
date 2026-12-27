#include "version.hpp"
#include "../include/offline_archive_reader.hpp"
static_assert(foundation::major == 0);
static_assert([] {
    landos::OfflineArchiveReader<> reader;
    flightos::diagnostics::OfflineRecord out{};
    return reader.read(nullptr, 0, out) == flightos::comms::Delivery::malformed;
}());
