// Wire contract tests. They use only the protocol headers.
// Usage: protocol-test tests/protocol/reference-frames-v2.txt
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "protocol/offline_frame.hpp"

using namespace flightos;
using foundation::u16;
using foundation::u32;
using foundation::u64;
using foundation::u8;
using foundation::usize;
using offline::Type;
using offline::Unit;
using V = telemetry::Validity;
using D = comms::Delivery;

// Serialized values are part of the wire contract.
static_assert(static_cast<int>(flightos::offline::Category::diagnostics) == 0);
static_assert(static_cast<int>(flightos::offline::Category::software) == 1);
static_assert(static_cast<int>(flightos::offline::Category::maintenance) == 2);
static_assert(static_cast<int>(flightos::offline::Category::inventory) == 3);
static_assert(static_cast<int>(flightos::offline::Category::energy_records) == 4);
static_assert(static_cast<int>(flightos::offline::Category::airframe_records) == 5);
static_assert(static_cast<int>(flightos::offline::Category::communications_records) == 6);
static_assert(static_cast<int>(flightos::offline::Category::fault_records) == 7);
static_assert(static_cast<int>(flightos::offline::Category::history) == 8);
static_assert(static_cast<int>(flightos::offline::Type::boolean) == 1);
static_assert(static_cast<int>(flightos::offline::Type::uint16) == 2);
static_assert(static_cast<int>(flightos::offline::Type::uint32) == 3);
static_assert(static_cast<int>(flightos::offline::Type::uint64) == 4);
static_assert(static_cast<int>(flightos::offline::Type::identifier) == 5);
static_assert(static_cast<int>(flightos::offline::Type::reset_reason) == 6);
static_assert(static_cast<int>(flightos::offline::Type::int32) == 7);
static_assert(static_cast<int>(flightos::offline::Type::inspection_result) == 8);
static_assert(static_cast<int>(flightos::offline::Type::update_result) == 9);
static_assert(static_cast<int>(flightos::offline::Type::fault_severity) == 10);
static_assert(static_cast<int>(flightos::offline::ResetReason::unknown) == 0);
static_assert(static_cast<int>(flightos::offline::ResetReason::power_on) == 1);
static_assert(static_cast<int>(flightos::offline::ResetReason::software) == 2);
static_assert(static_cast<int>(flightos::offline::ResetReason::watchdog) == 3);
static_assert(static_cast<int>(flightos::offline::ResetReason::brownout) == 4);
static_assert(static_cast<int>(flightos::offline::ResetReason::external) == 5);
static_assert(static_cast<int>(flightos::offline::InspectionResult::unknown) == 0);
static_assert(static_cast<int>(flightos::offline::InspectionResult::passed) == 1);
static_assert(static_cast<int>(flightos::offline::InspectionResult::failed) == 2);
static_assert(static_cast<int>(flightos::offline::InspectionResult::deferred) == 3);
static_assert(static_cast<int>(flightos::offline::UpdateResult::unknown) == 0);
static_assert(static_cast<int>(flightos::offline::UpdateResult::succeeded) == 1);
static_assert(static_cast<int>(flightos::offline::UpdateResult::failed) == 2);
static_assert(static_cast<int>(flightos::offline::UpdateResult::rolled_back) == 3);
static_assert(static_cast<int>(flightos::offline::FaultSeverity::unknown) == 0);
static_assert(static_cast<int>(flightos::offline::FaultSeverity::informational) == 1);
static_assert(static_cast<int>(flightos::offline::FaultSeverity::warning) == 2);
static_assert(static_cast<int>(flightos::offline::FaultSeverity::error) == 3);
static_assert(static_cast<int>(flightos::offline::FaultSeverity::critical) == 4);
static_assert(static_cast<int>(flightos::telemetry::Validity::unavailable) == 0);
static_assert(static_cast<int>(flightos::telemetry::Validity::valid) == 1);
static_assert(static_cast<int>(flightos::telemetry::Validity::invalid) == 2);

static int failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

static bool same(const diagnostics::OfflineRecord& a, const diagnostics::OfflineRecord& b) {
    return a.field_id == b.field_id && a.category == b.category && a.validity == b.validity &&
        a.timestamp == b.timestamp && a.value.type == b.value.type &&
        a.value.length == b.value.length &&
        std::memcmp(a.value.bytes, b.value.bytes, sizeof(a.value.bytes)) == 0;
}

static bool unhex(const char* text, u8* out, usize n) {
    if (std::strlen(text) != 2 * n) return false;
    const auto digit = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (usize i = 0; i < n; ++i) {
        const int hi = digit(text[2*i]), lo = digit(text[2*i+1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<u8>(hi * 16 + lo);
    }
    return true;
}

// Simulated older dictionary: only the original boot counter is known.
constexpr foundation::Result<offline::Definition> older_lookup(u16 id) noexcept {
    return id == 100 ? offline::describe(id)
        : foundation::Result<offline::Definition>{foundation::Status::invalid_argument, {}};
}
using OlderReceiver = comms::Receiver<older_lookup>;
using Policy = comms::UnknownFieldPolicy;

// Every reference frame must decode to its listed record and re-encode unchanged.
static void reference_frames(const char* path) {
    std::FILE* file = std::fopen(path, "r");
    CHECK(file != nullptr);
    if (!file) return;
    unsigned id, type, validity, seq, length;
    unsigned long long timestamp;
    char value[65], frame[2 * comms::size + 1];
    unsigned lines = 0;
    OlderReceiver older(1, Policy::skip);
    diagnostics::OfflineRecord old_out{};
    unsigned covered[1U << 16][3]{};
    while (std::fscanf(file, "%u %u %u %u %llu %u %64s %116s", &id, &type, &validity, &seq,
                       &timestamp, &length, value, frame) == 8) {
        ++lines;
        if (id > UINT16_MAX || type < 1 || type > 10 || validity > 2 ||
            length > offline::value_capacity || seq != lines) {
            CHECK(false);
            continue;
        }
        diagnostics::OfflineRecord expected{}, decoded{};
        const auto def = offline::describe(static_cast<u16>(id));
        CHECK(def.ok());
        if (!def.ok()) continue;
        expected.field_id = static_cast<u16>(id);
        expected.category = def.value.category;
        expected.validity = static_cast<V>(validity);
        expected.timestamp = timestamp;
        expected.value.type = static_cast<Type>(type);
        expected.value.length = static_cast<u8>(length);
        u8 wire[comms::size]{};
        CHECK(unhex(value, expected.value.bytes, offline::value_capacity));
        CHECK(unhex(frame, wire, comms::size));
        comms::Receiver<> rx(seq);
        CHECK(rx.receive(wire, comms::size, decoded) == D::accepted);
        CHECK(same(decoded, expected));
        const auto previous = old_out;
        CHECK(older.receive(wire, comms::size, old_out) ==
              (id == 100 ? D::accepted : D::unsupported_field));
        CHECK(same(old_out, id == 100 ? expected : previous));
        comms::Frame encoded{};
        CHECK(comms::encode(expected, seq, encoded));
        CHECK(std::memcmp(encoded.bytes, wire, comms::size) == 0);
        ++covered[id][validity];
    }
    CHECK(std::feof(file));
    std::fclose(file);
    CHECK(lines == 260);
    for (const auto& def : offline::dictionary) {
        const auto& counts = covered[static_cast<u16>(def.id)];
        CHECK(counts[0] == 1 && counts[1] == 3 && counts[2] == 1);
    }
}

static const offline::Definition* first(Type type, Unit unit) {
    for (const auto& def : offline::dictionary)
        if (def.type == type && (unit == Unit::none || def.unit == unit)) return &def;
    return nullptr;
}

// One step past each limit must be refused.
static void out_of_range_values() {
    auto refused = [](const offline::Definition* def, offline::Value v) {
        return def && !offline::valid_value(*def, v, V::valid);
    };
    auto num = [](Type t, u8 n, u64 v) { return offline::integer_value(t, n, v); };
    CHECK(refused(first(Type::boolean, Unit::none), num(Type::boolean, 1, 2)));
    CHECK(refused(first(Type::uint16, Unit::basis_points), num(Type::uint16, 2, 10001)));
    CHECK(refused(first(Type::int32, Unit::millidegrees_celsius),
                  num(Type::int32, 4, static_cast<u32>(-273151))));
    CHECK(refused(first(Type::reset_reason, Unit::none), num(Type::reset_reason, 1, 6)));
    CHECK(refused(first(Type::inspection_result, Unit::none), num(Type::inspection_result, 1, 4)));
    CHECK(refused(first(Type::update_result, Unit::none), num(Type::update_result, 1, 4)));
    CHECK(refused(first(Type::fault_severity, Unit::none), num(Type::fault_severity, 1, 5)));
    CHECK(refused(first(Type::uint32, Unit::none), num(Type::uint32, 3, 1)));
    CHECK(refused(first(Type::uint64, Unit::none), num(Type::uint64, 7, 1)));
    const auto* name = first(Type::identifier, Unit::none);
    CHECK(refused(name, num(Type::identifier, 0, 0)));
    CHECK(refused(name, num(Type::identifier, 1, 31)));
    CHECK(refused(name, num(Type::identifier, 1, 127)));
    offline::Value longest{};
    longest.type = Type::identifier;
    longest.length = 33;
    std::memset(longest.bytes, 'a', sizeof(longest.bytes));
    CHECK(refused(name, longest));
    CHECK(!offline::Identifier::from({"", 0}).ok());
    CHECK(!offline::Identifier::from({"123456789012345678901234567890123", 33}).ok());
}

static comms::Frame frame_for(u32 seq) {
    const auto def = offline::describe(100).value;
    diagnostics::OfflineRecord r{};
    r.field_id = 100;
    r.category = def.category;
    r.validity = V::valid;
    r.value = offline::pack(u64{7});
    comms::Frame f{};
    CHECK(comms::encode(r, seq, f));
    return f;
}

// A rejected frame must leave both the output and the sequence baseline alone.
static void expect_malformed(const u8* bytes, usize n) {
    comms::Receiver<> rx;
    diagnostics::OfflineRecord out{};
    out.field_id = 0xbeef;
    CHECK(rx.receive(bytes, n, out) == D::malformed);
    CHECK(out.field_id == 0xbeef);
    const auto good = frame_for(1);
    CHECK(rx.receive(good.bytes, comms::size, out) == D::accepted);
}

static void malformed_frames() {
    const auto good = frame_for(1);
    u8 longer[comms::size + 1]{};
    std::memcpy(longer, good.bytes, comms::size);
    expect_malformed(nullptr, comms::size);
    expect_malformed(good.bytes, 0);
    expect_malformed(good.bytes, comms::size - 1);
    expect_malformed(longer, comms::size + 1);
    for (usize bit = 0; bit < comms::size * 8; ++bit) {
        auto f = good;
        f.bytes[bit / 8] ^= static_cast<u8>(1U << (bit % 8));
        expect_malformed(f.bytes, comms::size);
    }
    // Correct CRC, wrong contents: {offset, value}.
    const unsigned cases[][2] = {
        {0, 'X'}, {1, 'X'}, {2, 1}, {2, 3}, {3, 45},  // magic, version, length
        {8, 0xff},                                    // unknown field id
        {10, 1}, {10, 9},                             // category
        {11, 0}, {11, 2}, {11, 3},                    // validity
        {12, 0}, {12, 3}, {12, 11},                   // type
        {13, 7}, {13, 9}, {13, 33},                   // value length
        {30, 1},                                      // nonzero padding
    };
    for (const auto& c : cases) {
        auto f = good;
        f.bytes[c[0]] = static_cast<u8>(c[1]);
        const u32 crc = comms::checksum(f.bytes, comms::checked);
        for (usize i = 0; i < 4; ++i) f.bytes[comms::checked + i] = static_cast<u8>(crc >> (8 * i));
        expect_malformed(f.bytes, comms::size);
    }
}

static D deliver(comms::Receiver<>& rx, u32 seq) {
    const auto f = frame_for(seq);
    diagnostics::OfflineRecord out{};
    return rx.receive(f.bytes, comms::size, out);
}

static void sequence_rules() {
    comms::Receiver<> wrap(0xfffffffeU);
    for (u32 seq : {0xfffffffeU, 0xffffffffU, 0U, 1U}) CHECK(deliver(wrap, seq) == D::accepted);
    CHECK(deliver(wrap, 1U) == D::duplicate);
    CHECK(deliver(wrap, 0xffffffffU) == D::stale);

    comms::Receiver<> lost(0xffffffffU);
    CHECK(deliver(lost, 0xffffffffU) == D::accepted);
    CHECK(deliver(lost, 1U) == D::gap);  // 0 was never delivered

    comms::Receiver<> half;
    CHECK(deliver(half, 1U) == D::accepted);
    CHECK(deliver(half, 1U + 0x80000000U) == D::stale);
    CHECK(deliver(half, 1U + 0x7fffffffU) == D::gap);

    comms::Receiver<> from_start;
    CHECK(deliver(from_start, 2U) == D::gap);
    auto joined = comms::Receiver<>::late_join();
    CHECK(deliver(joined, 2U) == D::accepted);
}

static void rechecksum(comms::Frame& frame) {
    const auto crc = comms::checksum(frame.bytes, comms::checked);
    for (usize i = 0; i < 4; ++i)
        frame.bytes[comms::checked+i] = static_cast<u8>(crc >> (8*i));
}

static comms::Frame warning_frame(u32 seq) {
    diagnostics::OfflineRecord r{};
    r.field_id = 101;
    r.category = offline::Category::diagnostics;
    r.validity = V::valid;
    r.value = offline::pack(u32{42});
    comms::Frame f{};
    CHECK(comms::encode(r, seq, f));
    return f;
}

static void version_skew() {
    diagnostics::OfflineRecord out{};
    out.field_id = 0xbeef;
    const auto sentinel = out;
    auto receive = [&](auto& rx, const comms::Frame& f) {
        return rx.receive(f.bytes, comms::size, out);
    };
    OlderReceiver strict;
    CHECK(receive(strict, warning_frame(1)) == D::malformed);
    CHECK(same(out, sentinel));
    CHECK(receive(strict, frame_for(2)) == D::gap);

    OlderReceiver compatible(1, Policy::skip);
    out = sentinel;
    CHECK(receive(compatible, warning_frame(1)) == D::unsupported_field);
    CHECK(same(out, sentinel));
    CHECK(receive(compatible, warning_frame(1)) == D::duplicate);
    CHECK(receive(compatible, frame_for(2)) == D::accepted);
    const auto known = out;
    CHECK(receive(compatible, warning_frame(1)) == D::stale);
    CHECK(receive(compatible, warning_frame(4)) == D::unsupported_field_gap);
    CHECK(same(out, known));
    CHECK(receive(compatible, frame_for(5)) == D::accepted);

    OlderReceiver initial_gap(1, Policy::skip);
    CHECK(receive(initial_gap, warning_frame(2)) == D::unsupported_field_gap);
    CHECK(receive(initial_gap, frame_for(3)) == D::accepted);
    auto late = OlderReceiver::late_join(Policy::skip);
    CHECK(receive(late, warning_frame(90)) == D::unsupported_field);
    CHECK(receive(late, frame_for(91)) == D::accepted);
    OlderReceiver wrap(0xffffffffU, Policy::skip);
    CHECK(receive(wrap, warning_frame(0xffffffffU)) == D::unsupported_field);
    CHECK(receive(wrap, frame_for(0)) == D::accepted);
    CHECK(receive(wrap, warning_frame(2)) == D::unsupported_field_gap);
    CHECK(receive(wrap, frame_for(3)) == D::accepted);

    // Even with an intact CRC, malformed records are not compatibility skips.
    const unsigned cases[][2] = {
        {8, 0}, {10, 9}, {11, 3}, {11, 0}, {12, 0},
        {12, 11}, {12, 1}, {13, 3}, {13, 33}, {30, 1}
    };
    for (const auto& c : cases) {
        OlderReceiver rx(1, Policy::skip);
        auto f = warning_frame(1);
        f.bytes[c[0]] = static_cast<u8>(c[1]);
        rechecksum(f);
        out = sentinel;
        CHECK(receive(rx, f) == D::malformed);
        CHECK(same(out, sentinel));
        CHECK(receive(rx, frame_for(1)) == D::accepted);
    }
    OlderReceiver crc_rx(1, Policy::skip);
    auto broken = warning_frame(1);
    broken.bytes[comms::checked] ^= 1;
    CHECK(receive(crc_rx, broken) == D::malformed);
    CHECK(receive(crc_rx, frame_for(1)) == D::accepted);

    // Known-field constraints cannot be bypassed by the compatibility policy.
    comms::Receiver<> full(1, Policy::skip);
    auto wrong_category = frame_for(1);
    wrong_category.bytes[10] = 1;
    rechecksum(wrong_category);
    CHECK(receive(full, wrong_category) == D::malformed);
    CHECK(receive(full, frame_for(1)) == D::accepted);
    diagnostics::OfflineRecord capacity{};
    capacity.field_id = 603;
    capacity.category = offline::Category::energy_records;
    capacity.validity = V::valid;
    capacity.value = offline::pack(u16{10000});
    comms::Frame bad_range{};
    CHECK(comms::encode(capacity, 2, bad_range));
    bad_range.bytes[22] = 0x11; // 10001 basis points
    rechecksum(bad_range);
    CHECK(receive(full, bad_range) == D::malformed);
    CHECK(receive(full, frame_for(2)) == D::accepted);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    reference_frames(argv[1]);
    out_of_range_values();
    malformed_frames();
    sequence_rules();
    version_skew();
    std::printf("protocol tests: %d failure(s)\n", failures);
    return failures ? 1 : 0;
}
