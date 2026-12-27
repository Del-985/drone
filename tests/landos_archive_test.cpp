// LandOS depends only on shared protocol headers; no FlightOS kernel includes.
#include "../ground-os/include/offline_record_store.hpp"
#include <cstdio>
#include <cstring>

using namespace flightos;
using namespace foundation;
using landos::Storage;
using comms::Delivery;
using offline::Id;
using telemetry::Validity;

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    std::printf("line %d: %s\n", __LINE__, #condition); ++failures; \
} } while (0)

static bool same(const diagnostics::OfflineRecord& a, const diagnostics::OfflineRecord& b) {
    u8 left[diagnostics::frame_bytes]{}, right[diagnostics::frame_bytes]{};
    diagnostics::encode_record(a, left);
    diagnostics::encode_record(b, right);
    return std::memcmp(left, right, sizeof(left)) == 0;
}

static bool unhex(const char* hex, comms::Frame& frame) {
    if (std::strlen(hex) != 2 * comms::size) return false;
    const auto digit = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    for (usize i = 0; i < comms::size; ++i) {
        const int high = digit(hex[2*i]), low = digit(hex[2*i+1]);
        if (high < 0 || low < 0) return false;
        frame.bytes[i] = static_cast<u8>(high * 16 + low);
    }
    return true;
}

template<class T>
static diagnostics::OfflineRecord record(Id id, T value, u64 timestamp) {
    const auto def = offline::describe(static_cast<u16>(id));
    CHECK(def.ok());
    return {timestamp, offline::pack(value), static_cast<u16>(id), def.value.category, Validity::valid};
}

static comms::Frame frame(const diagnostics::OfflineRecord& r, u32 sequence) {
    comms::Frame f{};
    CHECK(comms::encode(r, sequence, f));
    return f;
}

template<class Store>
static landos::ImportResult ingest(Store& store, const comms::Frame& f) {
    return store.ingest(f.bytes, comms::size);
}

static void reference_frames(const char* path) {
    auto* file = std::fopen(path, "r");
    CHECK(file != nullptr);
    if (!file) return;
    landos::OfflineArchiveStore<> archive;
    for (const auto& def : offline::dictionary) {
        const auto s = archive.records().sample(def.id);
        CHECK(s.ok() && !s.value.received && s.value.record.timestamp == 0 &&
            s.value.record.validity == Validity::unavailable &&
            s.value.record.value.type == def.type && s.value.record.value.length == 0);
    }
    unsigned lines = 0, older = 0, id, type, validity, seq, length;
    unsigned long long timestamp;
    char value[65], hex[117];
    while (std::fscanf(file, "%u %u %u %u %llu %u %64s %116s",
        &id, &type, &validity, &seq, &timestamp, &length, value, hex) == 8) {
        ++lines;
        comms::Frame f{};
        CHECK(unhex(hex, f));
        const auto expected = diagnostics::decode_record(f.bytes + comms::prefix);
        // Boundary fixtures deliberately reuse timestamps 0 and UINT64_MAX.
        // Each must round-trip on its own; the continuous archive must also
        // reject a timestamp regression without treating it as frame loss.
        landos::OfflineArchiveStore<> isolated(seq);
        const auto one = ingest(isolated, f);
        const auto single = isolated.records().sample(static_cast<Id>(id));
        CHECK(one.delivery == Delivery::accepted && one.storage == Storage::stored);
        CHECK(single.ok() && single.value.received && same(single.value.record, expected));
        const auto previous = archive.records().sample(static_cast<Id>(id));
        const bool regression = previous.value.received &&
            expected.timestamp < previous.value.record.timestamp;
        if (regression) ++older;
        const auto result = ingest(archive, f);
        CHECK(result.delivery == Delivery::accepted &&
              result.storage == (regression ? Storage::older_timestamp : Storage::stored));
        const auto s = archive.records().sample(static_cast<Id>(id));
        CHECK(s.ok() && s.value.received &&
            same(s.value.record, regression ? previous.value.record : expected));
    }
    CHECK(std::feof(file) && lines == 260 && older == offline::count);
    std::fclose(file);
    for (const auto& def : offline::dictionary)
        CHECK(archive.records().sample(def.id).value.received);
}

static void typed_and_missing() {
    landos::OfflineRecordStore store;
    const auto boot = record(Id::boot_count, u64{UINT64_MAX}, 5);
    CHECK(store.apply(boot) == Storage::stored);
    CHECK(store.state().boot_count.value == UINT64_MAX);
    CHECK(store.apply(record(Id::self_test_passed, true, 0)) == Storage::stored);
    CHECK(store.state().self_test_passed.value);
    CHECK(store.apply(record(Id::reset_reason, offline::ResetReason::watchdog, 1)) == Storage::stored);
    CHECK(store.state().reset_reason.value == offline::ResetReason::watchdog);
    const auto name = offline::Identifier::from({"test-build", 10});
    CHECK(name.ok());
    CHECK(store.apply(record(Id::firmware_version, name.value, 1)) == Storage::stored);
    CHECK(store.state().firmware_version.value.length == 10 &&
        store.state().firmware_version.value.bytes[9] == 'd');
    CHECK(store.apply(record(Id::battery_inspection_temperature_mc, offline::i32{-273150}, 1)) ==
        Storage::stored);
    CHECK(store.state().battery_inspection_temperature_mc.value == -273150);

    auto missing = record(Id::boot_count, u64{0}, 6);
    missing.value = offline::missing(offline::Type::uint64);
    missing.validity = Validity::unavailable;
    CHECK(store.apply(missing) == Storage::stored);
    CHECK(store.state().boot_count.value == 0 && store.state().boot_count.record_timestamp == 6);
    CHECK(store.sample(Id::boot_count).value.received &&
        same(store.sample(Id::boot_count).value.record, missing));
    CHECK(store.apply(boot) == Storage::older_timestamp);
    CHECK(same(store.sample(Id::boot_count).value.record, missing));
    missing.validity = Validity::invalid;
    CHECK(store.apply(missing) == Storage::stored); // Equal timestamp: later accepted record wins.
    CHECK(store.state().boot_count.validity == Validity::invalid);
    CHECK(!store.sample(static_cast<Id>(0)).ok());

    auto zero = record(Id::diagnostic_warning_count, u32{0}, 0);
    zero.value = offline::missing(offline::Type::uint32);
    zero.validity = Validity::unavailable;
    CHECK(store.apply(zero) == Storage::stored);
    CHECK(store.sample(Id::diagnostic_warning_count).value.received);
    CHECK(!store.sample(Id::diagnostic_error_count).value.received);

    auto invalid = record(Id::boot_count, u64{2}, 7);
    invalid.category = offline::Category::software;
    CHECK(store.apply(invalid) == Storage::invalid_record);
    invalid.category = offline::Category::diagnostics;
    invalid.value = offline::pack(u32{2});
    CHECK(store.apply(invalid) == Storage::invalid_record);
    invalid.value = offline::pack(u64{2});
    invalid.validity = Validity::invalid;
    CHECK(store.apply(invalid) == Storage::invalid_record);
    CHECK(same(store.sample(Id::boot_count).value.record, missing));
    CHECK(store.apply(record(Id::battery_capacity_basis_points, u16{10001}, 0)) ==
        Storage::invalid_record);
    CHECK(!store.sample(Id::battery_capacity_basis_points).value.received);
    const auto def = offline::describe(static_cast<u16>(Id::boot_count)).value;
    CHECK(!offline::unpack<u32>(def, boot.value).ok());
    CHECK(!offline::unpack<u64>(def, missing.value).ok());
}

constexpr Result<offline::Definition> older_lookup(u16 id) noexcept {
    return id == 100 ? offline::describe(id) : Result<offline::Definition>{Status::invalid_argument, {}};
}

static void ordered_archive() {
    landos::OfflineArchiveStore<older_lookup> archive;
    const auto boot = [](u64 value, u64 time, u32 seq) {
        return frame(record(Id::boot_count, value, time), seq);
    };
    const auto other = [](u32 seq) {
        return frame(record(Id::diagnostic_warning_count, u32{42}, 10), seq);
    };
    const auto expect = [&](const comms::Frame& f, Delivery delivery, Storage storage) {
        const auto result = ingest(archive, f);
        CHECK(result.delivery == delivery && result.storage == storage);
    };
    expect(boot(7, 10, 1), Delivery::accepted, Storage::stored);
    expect(other(2), Delivery::unsupported_field, Storage::not_stored);
    expect(other(4), Delivery::unsupported_field_gap, Storage::not_stored);
    expect(boot(8, 9, 5), Delivery::accepted, Storage::older_timestamp);
    expect(boot(9, 12, 5), Delivery::duplicate, Storage::not_stored);
    expect(boot(9, 12, 3), Delivery::stale, Storage::not_stored);
    auto bad = boot(9, 12, 6);
    bad.bytes[comms::checked] ^= 1;
    expect(bad, Delivery::malformed, Storage::not_stored);
    CHECK(archive.records().state().boot_count.value == 7);
    CHECK(!archive.records().sample(Id::diagnostic_warning_count).value.received);
    expect(boot(10, 10, 7), Delivery::gap, Storage::stored);
    CHECK(archive.records().state().boot_count.value == 10);
    archive = landos::OfflineArchiveStore<older_lookup>{};
    CHECK(!archive.records().sample(Id::boot_count).value.received);
    expect(boot(1, 0, 1), Delivery::accepted, Storage::stored);
    auto joined = landos::OfflineArchiveStore<>::late_join();
    const auto result = ingest(joined, boot(2, 0, 400));
    CHECK(result.delivery == Delivery::accepted && result.storage == Storage::stored);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    reference_frames(argv[1]);
    typed_and_missing();
    ordered_archive();
    std::printf("LandOS archive tests: %d failure(s)\n", failures);
    return failures ? 1 : 0;
}
