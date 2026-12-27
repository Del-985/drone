#pragma once
#include "offline_archive_reader.hpp"

namespace landos {
namespace schema = flightos::offline;
using flightos::diagnostics::OfflineRecord;
using flightos::comms::Delivery;

enum class Storage { not_stored, stored, older_timestamp, invalid_record };

struct StoredSample {
    OfflineRecord record{};
    bool received = false;
};

// Latest sample for each shared offline field; one instance per archive stream.
// Owns its typed state, not the dictionary. Single execution context only.
class OfflineRecordStore {
    schema::State state_{};
    bool received_[schema::count]{};

    static constexpr foundation::usize index(schema::Id id) noexcept {
        for (foundation::usize i = 0; i < schema::count; ++i)
            if (schema::dictionary[i].id == id) return i;
        return schema::count;
    }

    template<class T>
    constexpr Storage update(schema::Field<T>& field, foundation::usize i,
        const schema::Definition& definition, const OfflineRecord& record) noexcept {
        if (received_[i] && record.timestamp < field.record_timestamp)
            return Storage::older_timestamp;
        T value{};
        if (record.validity == schema::Validity::valid) {
            const auto decoded = schema::unpack<T>(definition, record.value);
            if (!decoded.ok()) return Storage::invalid_record;
            value = decoded.value;
        }
        field = {value, record.timestamp, record.validity};
        received_[i] = true;
        return Storage::stored;
    }

public:
    constexpr const schema::State& state() const noexcept { return state_; }

    // Also usable with previously decoded records. Validate the complete record
    // before updating state; missing values clear the previous typed value.
    constexpr Storage apply(const OfflineRecord& record) noexcept {
        const auto id = static_cast<schema::Id>(record.field_id);
        const auto i = index(id);
        if (i == schema::count) return Storage::invalid_record;
        const auto& def = schema::dictionary[i];
        if (def.category != record.category ||
            !schema::valid_value(def, record.value, record.validity))
            return Storage::invalid_record;
        switch (id) {
#define FLIGHTOS_OFFLINE_FIELD(number, name, cpp_type, cat, unit) \
        case schema::Id::name: return update(state_.name, i, def, record);
#include "protocol/offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
        }
        return Storage::invalid_record;
    }

    // Return a canonical record for generic consumers, including initial
    // unavailable fields. received distinguishes never seen from explicit missing.
    constexpr foundation::Result<StoredSample> sample(schema::Id id) const noexcept {
        const auto i = index(id);
        if (i == schema::count) return {foundation::Status::invalid_argument, {}};
        const auto& def = schema::dictionary[i];
        switch (id) {
#define FLIGHTOS_OFFLINE_FIELD(number, name, cpp_type, cat, unit) \
        case schema::Id::name: { \
            const auto& field = state_.name; \
            return {foundation::Status::ok, {{field.record_timestamp, \
                field.validity == schema::Validity::valid ? schema::pack(field.value) : \
                    schema::missing(def.type), number, def.category, field.validity}, received_[i]}}; \
        }
#include "protocol/offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
        }
        return {foundation::Status::invalid_argument, {}};
    }
};

struct ImportResult {
    Delivery delivery = Delivery::malformed;
    Storage storage = Storage::not_stored;
};

// Own both the ordered reader and latest-record snapshot for one archive.
// Construct a new instance for a new producer session, clearing both together.
template<auto Lookup = flightos::diagnostics::lookup_field>
class OfflineArchiveStore {
    OfflineArchiveReader<Lookup> reader_;
    OfflineRecordStore records_{};
    constexpr explicit OfflineArchiveStore(OfflineArchiveReader<Lookup> reader) noexcept
        : reader_(reader) {}
public:
    constexpr explicit OfflineArchiveStore(foundation::u32 first_expected = 1) noexcept
        : reader_(first_expected) {}

    static constexpr OfflineArchiveStore late_join() noexcept {
        return OfflineArchiveStore{OfflineArchiveReader<Lookup>::late_join()};
    }

    constexpr ImportResult ingest(const foundation::u8* bytes, foundation::usize size) noexcept {
        OfflineRecord record{};
        const auto delivery = reader_.read(bytes, size, record);
        if (delivery != Delivery::accepted && delivery != Delivery::gap)
            return {delivery, Storage::not_stored};
        return {delivery, records_.apply(record)};
    }

    constexpr const OfflineRecordStore& records() const noexcept { return records_; }
};

}
