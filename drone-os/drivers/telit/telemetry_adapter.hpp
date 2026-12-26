#pragma once
#include "fn990a40.hpp"
#include "../../telemetry/live_store.hpp"

namespace flightos::drivers::telit {

// The asset serial number is distinct from device identity and is not inferred.
inline Status publish_firmware(const Probe& probe, live::Store& store, u64 timestamp_ns) noexcept {
    if (probe.phase() != Phase::complete || probe.report().firmware.validity != Validity::valid)
        return Status::invalid_argument;
    return store.publish<offline::Id::modem_firmware_version>(probe.report().firmware.value, timestamp_ns);
}
}
