// FlightOS producer side: only a permanently dropped record leaves a gap.
#include "comms/offline_frame.hpp"

using namespace flightos;

int main() {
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
