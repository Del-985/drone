#include "version.hpp"
#include "../include/offline_record_store.hpp"
static_assert(foundation::major == 0);
static_assert([] {
    landos::OfflineArchiveReader<> reader;
    flightos::diagnostics::OfflineRecord out{};
    return reader.read(nullptr, 0, out) == flightos::comms::Delivery::malformed;
}());
static_assert([] {
    landos::OfflineArchiveStore<> archive;
    const auto initial = archive.records().sample(flightos::offline::Id::boot_count);
    return initial.ok() && !initial.value.received &&
        initial.value.record.validity == flightos::telemetry::Validity::unavailable &&
        archive.ingest(nullptr, 0).storage == landos::Storage::not_stored;
}());
