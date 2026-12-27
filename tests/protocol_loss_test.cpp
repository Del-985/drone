// FlightOS producer side: only a permanently dropped record leaves a gap.
#include "comms/offline_frame.hpp"
#include "../ground-os/include/offline_record_store.hpp"

using namespace flightos;

// Older LandOS sees only field 100, while the FlightOS recorder uses both fields.
constexpr foundation::Result<offline::Definition> older_lookup(foundation::u16 id) noexcept {
    return id == 100 ? offline::describe(id)
        : foundation::Result<offline::Definition>{foundation::Status::invalid_argument, {}};
}

static bool landos_archive() {
    diagnostics::OfflineRecorder<1> recorder;
    landos::OfflineArchiveStore<older_lookup> archive;
    using D = comms::Delivery;
    const auto put = [&](foundation::u16 id, offline::Value value) {
        return recorder.record(1, id, 0, value, telemetry::Validity::valid).ok();
    };
    const auto read = [&](D expected, landos::Storage storage) {
        ipc::MessageHeader header{};
        diagnostics::OfflineRecord record{};
        comms::Frame frame{};
        if (recorder.pop(header, record) != foundation::Status::ok ||
            !comms::encode(record, header.sequence, frame)) return false;
        const auto result = archive.ingest(frame.bytes, comms::size);
        return result.delivery == expected && result.storage == storage;
    };
    const auto boot = [&](foundation::u8 value) {
        const auto& sample = archive.records().state().boot_count;
        return sample.validity == telemetry::Validity::valid && sample.value == value;
    };
    if (!put(100, offline::pack(foundation::u64{1})) || !read(D::accepted, landos::Storage::stored) ||
        !boot(1)) return false;
    if (!put(101, offline::pack(foundation::u32{2})) ||
        !read(D::unsupported_field, landos::Storage::not_stored) || !boot(1)) return false;
    if (!put(100, offline::pack(foundation::u64{3})) || !read(D::accepted, landos::Storage::stored) ||
        !boot(3)) return false;
    recorder.report_drop();
    if (!put(101, offline::pack(foundation::u32{4})) ||
        !read(D::unsupported_field_gap, landos::Storage::not_stored) || !boot(3)) return false;
    return put(100, offline::pack(foundation::u64{5})) &&
        read(D::accepted, landos::Storage::stored) && boot(5);
}

int main() {
    if (!landos_archive()) return 6;
    diagnostics::OfflineRecorder<1> recorder;
    comms::Receiver<> rx;
    const auto put = [&](foundation::u64 v) {
        return recorder.record(1, 100, v, offline::pack(v), telemetry::Validity::valid).ok();
    };
    const auto deliver = [&] {
        ipc::MessageHeader header{};
        diagnostics::OfflineRecord record{}, out{};
        comms::Frame frame{};
        if (recorder.pop(header, record) != foundation::Status::ok ||
            !comms::encode(record, header.sequence, frame)) return comms::Delivery::malformed;
        return rx.receive(frame.bytes, comms::size, out);
    };
    using D = comms::Delivery;
    if (!put(1) || put(2) || deliver() != D::accepted) return 1;  // refused, to be retried
    if (!put(2) || deliver() != D::accepted) return 2;            // retry leaves no gap
    if (!put(3) || put(4)) return 3;
    recorder.report_drop();                                       // record 4 abandoned
    if (deliver() != D::accepted || !put(5) || deliver() != D::gap) return 4;
    return recorder.dropped() == 1 ? 0 : 5;
}
