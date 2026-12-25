#pragma once
#include "telemetry_schema.hpp"
namespace flightos::offline {
enum class Category : foundation::u8 { diagnostics, software, maintenance, inventory, energy_records, airframe_records, communications_records, payload_records, fault_records, history };
enum class Unit : foundation::u8 { count };
template<class T> struct Field {
    T value{};
    foundation::u64 record_timestamp{};
    telemetry::Validity validity{telemetry::Validity::unavailable};
};
struct State {
    Field<foundation::u64> diagnostic_information{};
    Field<foundation::u64> diagnostic_warnings{};
    Field<foundation::u64> diagnostic_errors{};
    Field<foundation::u64> test_cases_passed{};
    Field<foundation::u64> test_cases_failed{};
    Field<foundation::u64> invalid_records{};
    Field<foundation::u64> log_records{};
    Field<foundation::u64> archived_logs{};
    Field<foundation::u64> report_count{};
    Field<foundation::u64> review_count{};
    Field<foundation::u64> software_major{};
    Field<foundation::u64> software_minor{};
    Field<foundation::u64> software_patch{};
    Field<foundation::u64> schema_revision{};
    Field<foundation::u64> build_number{};
    Field<foundation::u64> dependency_count{};
    Field<foundation::u64> test_suite_count{};
    Field<foundation::u64> test_skip_count{};
    Field<foundation::u64> test_timeout_count{};
    Field<foundation::u64> documentation_revision{};
    Field<foundation::u64> inspection_count{};
    Field<foundation::u64> inspection_pass_count{};
    Field<foundation::u64> inspection_fail_count{};
    Field<foundation::u64> inspection_deferred_count{};
    Field<foundation::u64> service_count{};
    Field<foundation::u64> repair_count{};
    Field<foundation::u64> replacement_count{};
    Field<foundation::u64> calibration_record_count{};
    Field<foundation::u64> maintenance_ticket_count{};
    Field<foundation::u64> open_ticket_count{};
    Field<foundation::u64> asset_count{};
    Field<foundation::u64> spare_count{};
    Field<foundation::u64> retired_asset_count{};
    Field<foundation::u64> inventory_revision{};
    Field<foundation::u64> missing_asset_count{};
    Field<foundation::u64> checked_asset_count{};
    Field<foundation::u64> component_record_count{};
    Field<foundation::u64> supplier_record_count{};
    Field<foundation::u64> warranty_record_count{};
    Field<foundation::u64> inventory_audit_count{};
    Field<foundation::u64> battery_inspection_count{};
    Field<foundation::u64> battery_service_count{};
    Field<foundation::u64> battery_replacement_count{};
    Field<foundation::u64> charger_inspection_count{};
    Field<foundation::u64> charger_service_count{};
    Field<foundation::u64> electrical_report_count{};
    Field<foundation::u64> battery_report_count{};
    Field<foundation::u64> energy_audit_count{};
    Field<foundation::u64> battery_archive_count{};
    Field<foundation::u64> charger_archive_count{};
    Field<foundation::u64> structure_inspection_count{};
    Field<foundation::u64> structure_repair_count{};
    Field<foundation::u64> fastener_inspection_count{};
    Field<foundation::u64> enclosure_inspection_count{};
    Field<foundation::u64> enclosure_repair_count{};
    Field<foundation::u64> corrosion_report_count{};
    Field<foundation::u64> surface_report_count{};
    Field<foundation::u64> seal_report_count{};
    Field<foundation::u64> structural_archive_count{};
    Field<foundation::u64> inspection_photo_count{};
    Field<foundation::u64> communication_asset_count{};
    Field<foundation::u64> communication_inspection_count{};
    Field<foundation::u64> communication_repair_count{};
    Field<foundation::u64> cable_inspection_count{};
    Field<foundation::u64> connector_inspection_count{};
    Field<foundation::u64> antenna_inspection_count{};
    Field<foundation::u64> communication_report_count{};
    Field<foundation::u64> communication_archive_count{};
    Field<foundation::u64> cable_replacement_count{};
    Field<foundation::u64> connector_replacement_count{};
    Field<foundation::u64> payload_asset_count{};
    Field<foundation::u64> payload_inspection_count{};
    Field<foundation::u64> payload_repair_count{};
    Field<foundation::u64> payload_replacement_count{};
    Field<foundation::u64> payload_service_count{};
    Field<foundation::u64> payload_report_count{};
    Field<foundation::u64> payload_archive_count{};
    Field<foundation::u64> payload_accessory_count{};
    Field<foundation::u64> payload_warranty_count{};
    Field<foundation::u64> payload_audit_count{};
    Field<foundation::u64> fault_report_count{};
    Field<foundation::u64> fault_review_count{};
    Field<foundation::u64> fault_closed_count{};
    Field<foundation::u64> fault_open_count{};
    Field<foundation::u64> fault_duplicate_count{};
    Field<foundation::u64> fault_archive_count{};
    Field<foundation::u64> corrective_action_count{};
    Field<foundation::u64> preventive_action_count{};
    Field<foundation::u64> audit_finding_count{};
    Field<foundation::u64> audit_closed_count{};
    Field<foundation::u64> session_record_count{};
    Field<foundation::u64> imported_record_count{};
    Field<foundation::u64> exported_record_count{};
    Field<foundation::u64> rejected_import_count{};
    Field<foundation::u64> archive_record_count{};
    Field<foundation::u64> archive_batch_count{};
    Field<foundation::u64> report_export_count{};
    Field<foundation::u64> history_review_count{};
    Field<foundation::u64> history_revision{};
    Field<foundation::u64> history_note_count{};
};
struct Definition {
    foundation::u16 id;
    foundation::TextView name;
    Category category;
    Unit unit;
};
inline constexpr Definition dictionary[]={
    {1, {"diagnostic_information", 22}, Category::diagnostics, Unit::count},
    {2, {"diagnostic_warnings", 19}, Category::diagnostics, Unit::count},
    {3, {"diagnostic_errors", 17}, Category::diagnostics, Unit::count},
    {4, {"test_cases_passed", 17}, Category::diagnostics, Unit::count},
    {5, {"test_cases_failed", 17}, Category::diagnostics, Unit::count},
    {6, {"invalid_records", 15}, Category::diagnostics, Unit::count},
    {7, {"log_records", 11}, Category::diagnostics, Unit::count},
    {8, {"archived_logs", 13}, Category::diagnostics, Unit::count},
    {9, {"report_count", 12}, Category::diagnostics, Unit::count},
    {10, {"review_count", 12}, Category::diagnostics, Unit::count},
    {1000, {"software_major", 14}, Category::software, Unit::count},
    {1001, {"software_minor", 14}, Category::software, Unit::count},
    {1002, {"software_patch", 14}, Category::software, Unit::count},
    {1003, {"schema_revision", 15}, Category::software, Unit::count},
    {1004, {"build_number", 12}, Category::software, Unit::count},
    {1005, {"dependency_count", 16}, Category::software, Unit::count},
    {1006, {"test_suite_count", 16}, Category::software, Unit::count},
    {1007, {"test_skip_count", 15}, Category::software, Unit::count},
    {1008, {"test_timeout_count", 18}, Category::software, Unit::count},
    {1009, {"documentation_revision", 22}, Category::software, Unit::count},
    {2000, {"inspection_count", 16}, Category::maintenance, Unit::count},
    {2001, {"inspection_pass_count", 21}, Category::maintenance, Unit::count},
    {2002, {"inspection_fail_count", 21}, Category::maintenance, Unit::count},
    {2003, {"inspection_deferred_count", 25}, Category::maintenance, Unit::count},
    {2004, {"service_count", 13}, Category::maintenance, Unit::count},
    {2005, {"repair_count", 12}, Category::maintenance, Unit::count},
    {2006, {"replacement_count", 17}, Category::maintenance, Unit::count},
    {2007, {"calibration_record_count", 24}, Category::maintenance, Unit::count},
    {2008, {"maintenance_ticket_count", 24}, Category::maintenance, Unit::count},
    {2009, {"open_ticket_count", 17}, Category::maintenance, Unit::count},
    {3000, {"asset_count", 11}, Category::inventory, Unit::count},
    {3001, {"spare_count", 11}, Category::inventory, Unit::count},
    {3002, {"retired_asset_count", 19}, Category::inventory, Unit::count},
    {3003, {"inventory_revision", 18}, Category::inventory, Unit::count},
    {3004, {"missing_asset_count", 19}, Category::inventory, Unit::count},
    {3005, {"checked_asset_count", 19}, Category::inventory, Unit::count},
    {3006, {"component_record_count", 22}, Category::inventory, Unit::count},
    {3007, {"supplier_record_count", 21}, Category::inventory, Unit::count},
    {3008, {"warranty_record_count", 21}, Category::inventory, Unit::count},
    {3009, {"inventory_audit_count", 21}, Category::inventory, Unit::count},
    {4000, {"battery_inspection_count", 24}, Category::energy_records, Unit::count},
    {4001, {"battery_service_count", 21}, Category::energy_records, Unit::count},
    {4002, {"battery_replacement_count", 25}, Category::energy_records, Unit::count},
    {4003, {"charger_inspection_count", 24}, Category::energy_records, Unit::count},
    {4004, {"charger_service_count", 21}, Category::energy_records, Unit::count},
    {4005, {"electrical_report_count", 23}, Category::energy_records, Unit::count},
    {4006, {"battery_report_count", 20}, Category::energy_records, Unit::count},
    {4007, {"energy_audit_count", 18}, Category::energy_records, Unit::count},
    {4008, {"battery_archive_count", 21}, Category::energy_records, Unit::count},
    {4009, {"charger_archive_count", 21}, Category::energy_records, Unit::count},
    {5000, {"structure_inspection_count", 26}, Category::airframe_records, Unit::count},
    {5001, {"structure_repair_count", 22}, Category::airframe_records, Unit::count},
    {5002, {"fastener_inspection_count", 25}, Category::airframe_records, Unit::count},
    {5003, {"enclosure_inspection_count", 26}, Category::airframe_records, Unit::count},
    {5004, {"enclosure_repair_count", 22}, Category::airframe_records, Unit::count},
    {5005, {"corrosion_report_count", 22}, Category::airframe_records, Unit::count},
    {5006, {"surface_report_count", 20}, Category::airframe_records, Unit::count},
    {5007, {"seal_report_count", 17}, Category::airframe_records, Unit::count},
    {5008, {"structural_archive_count", 24}, Category::airframe_records, Unit::count},
    {5009, {"inspection_photo_count", 22}, Category::airframe_records, Unit::count},
    {6000, {"communication_asset_count", 25}, Category::communications_records, Unit::count},
    {6001, {"communication_inspection_count", 30}, Category::communications_records, Unit::count},
    {6002, {"communication_repair_count", 26}, Category::communications_records, Unit::count},
    {6003, {"cable_inspection_count", 22}, Category::communications_records, Unit::count},
    {6004, {"connector_inspection_count", 26}, Category::communications_records, Unit::count},
    {6005, {"antenna_inspection_count", 24}, Category::communications_records, Unit::count},
    {6006, {"communication_report_count", 26}, Category::communications_records, Unit::count},
    {6007, {"communication_archive_count", 27}, Category::communications_records, Unit::count},
    {6008, {"cable_replacement_count", 23}, Category::communications_records, Unit::count},
    {6009, {"connector_replacement_count", 27}, Category::communications_records, Unit::count},
    {7000, {"payload_asset_count", 19}, Category::payload_records, Unit::count},
    {7001, {"payload_inspection_count", 24}, Category::payload_records, Unit::count},
    {7002, {"payload_repair_count", 20}, Category::payload_records, Unit::count},
    {7003, {"payload_replacement_count", 25}, Category::payload_records, Unit::count},
    {7004, {"payload_service_count", 21}, Category::payload_records, Unit::count},
    {7005, {"payload_report_count", 20}, Category::payload_records, Unit::count},
    {7006, {"payload_archive_count", 21}, Category::payload_records, Unit::count},
    {7007, {"payload_accessory_count", 23}, Category::payload_records, Unit::count},
    {7008, {"payload_warranty_count", 22}, Category::payload_records, Unit::count},
    {7009, {"payload_audit_count", 19}, Category::payload_records, Unit::count},
    {8000, {"fault_report_count", 18}, Category::fault_records, Unit::count},
    {8001, {"fault_review_count", 18}, Category::fault_records, Unit::count},
    {8002, {"fault_closed_count", 18}, Category::fault_records, Unit::count},
    {8003, {"fault_open_count", 16}, Category::fault_records, Unit::count},
    {8004, {"fault_duplicate_count", 21}, Category::fault_records, Unit::count},
    {8005, {"fault_archive_count", 19}, Category::fault_records, Unit::count},
    {8006, {"corrective_action_count", 23}, Category::fault_records, Unit::count},
    {8007, {"preventive_action_count", 23}, Category::fault_records, Unit::count},
    {8008, {"audit_finding_count", 19}, Category::fault_records, Unit::count},
    {8009, {"audit_closed_count", 18}, Category::fault_records, Unit::count},
    {9000, {"session_record_count", 20}, Category::history, Unit::count},
    {9001, {"imported_record_count", 21}, Category::history, Unit::count},
    {9002, {"exported_record_count", 21}, Category::history, Unit::count},
    {9003, {"rejected_import_count", 21}, Category::history, Unit::count},
    {9004, {"archive_record_count", 20}, Category::history, Unit::count},
    {9005, {"archive_batch_count", 19}, Category::history, Unit::count},
    {9006, {"report_export_count", 19}, Category::history, Unit::count},
    {9007, {"history_review_count", 20}, Category::history, Unit::count},
    {9008, {"history_revision", 16}, Category::history, Unit::count},
    {9009, {"history_note_count", 18}, Category::history, Unit::count},
};
inline constexpr foundation::usize count=sizeof(dictionary)/sizeof(dictionary[0]);
constexpr bool unique() noexcept {
    for(foundation::usize i=0;i<count;++i)
        for(foundation::usize j=i+1;j<count;++j)
            if(dictionary[i].id==dictionary[j].id || foundation::equal(dictionary[i].name,dictionary[j].name)) return false;
    return true;
}
constexpr bool initialized(const State& s) noexcept {
    return s.diagnostic_information.value==0 && s.diagnostic_information.record_timestamp==0 && s.diagnostic_information.validity==telemetry::Validity::unavailable &&
        s.diagnostic_warnings.value==0 && s.diagnostic_warnings.record_timestamp==0 && s.diagnostic_warnings.validity==telemetry::Validity::unavailable &&
        s.diagnostic_errors.value==0 && s.diagnostic_errors.record_timestamp==0 && s.diagnostic_errors.validity==telemetry::Validity::unavailable &&
        s.test_cases_passed.value==0 && s.test_cases_passed.record_timestamp==0 && s.test_cases_passed.validity==telemetry::Validity::unavailable &&
        s.test_cases_failed.value==0 && s.test_cases_failed.record_timestamp==0 && s.test_cases_failed.validity==telemetry::Validity::unavailable &&
        s.invalid_records.value==0 && s.invalid_records.record_timestamp==0 && s.invalid_records.validity==telemetry::Validity::unavailable &&
        s.log_records.value==0 && s.log_records.record_timestamp==0 && s.log_records.validity==telemetry::Validity::unavailable &&
        s.archived_logs.value==0 && s.archived_logs.record_timestamp==0 && s.archived_logs.validity==telemetry::Validity::unavailable &&
        s.report_count.value==0 && s.report_count.record_timestamp==0 && s.report_count.validity==telemetry::Validity::unavailable &&
        s.review_count.value==0 && s.review_count.record_timestamp==0 && s.review_count.validity==telemetry::Validity::unavailable &&
        s.software_major.value==0 && s.software_major.record_timestamp==0 && s.software_major.validity==telemetry::Validity::unavailable &&
        s.software_minor.value==0 && s.software_minor.record_timestamp==0 && s.software_minor.validity==telemetry::Validity::unavailable &&
        s.software_patch.value==0 && s.software_patch.record_timestamp==0 && s.software_patch.validity==telemetry::Validity::unavailable &&
        s.schema_revision.value==0 && s.schema_revision.record_timestamp==0 && s.schema_revision.validity==telemetry::Validity::unavailable &&
        s.build_number.value==0 && s.build_number.record_timestamp==0 && s.build_number.validity==telemetry::Validity::unavailable &&
        s.dependency_count.value==0 && s.dependency_count.record_timestamp==0 && s.dependency_count.validity==telemetry::Validity::unavailable &&
        s.test_suite_count.value==0 && s.test_suite_count.record_timestamp==0 && s.test_suite_count.validity==telemetry::Validity::unavailable &&
        s.test_skip_count.value==0 && s.test_skip_count.record_timestamp==0 && s.test_skip_count.validity==telemetry::Validity::unavailable &&
        s.test_timeout_count.value==0 && s.test_timeout_count.record_timestamp==0 && s.test_timeout_count.validity==telemetry::Validity::unavailable &&
        s.documentation_revision.value==0 && s.documentation_revision.record_timestamp==0 && s.documentation_revision.validity==telemetry::Validity::unavailable &&
        s.inspection_count.value==0 && s.inspection_count.record_timestamp==0 && s.inspection_count.validity==telemetry::Validity::unavailable &&
        s.inspection_pass_count.value==0 && s.inspection_pass_count.record_timestamp==0 && s.inspection_pass_count.validity==telemetry::Validity::unavailable &&
        s.inspection_fail_count.value==0 && s.inspection_fail_count.record_timestamp==0 && s.inspection_fail_count.validity==telemetry::Validity::unavailable &&
        s.inspection_deferred_count.value==0 && s.inspection_deferred_count.record_timestamp==0 && s.inspection_deferred_count.validity==telemetry::Validity::unavailable &&
        s.service_count.value==0 && s.service_count.record_timestamp==0 && s.service_count.validity==telemetry::Validity::unavailable &&
        s.repair_count.value==0 && s.repair_count.record_timestamp==0 && s.repair_count.validity==telemetry::Validity::unavailable &&
        s.replacement_count.value==0 && s.replacement_count.record_timestamp==0 && s.replacement_count.validity==telemetry::Validity::unavailable &&
        s.calibration_record_count.value==0 && s.calibration_record_count.record_timestamp==0 && s.calibration_record_count.validity==telemetry::Validity::unavailable &&
        s.maintenance_ticket_count.value==0 && s.maintenance_ticket_count.record_timestamp==0 && s.maintenance_ticket_count.validity==telemetry::Validity::unavailable &&
        s.open_ticket_count.value==0 && s.open_ticket_count.record_timestamp==0 && s.open_ticket_count.validity==telemetry::Validity::unavailable &&
        s.asset_count.value==0 && s.asset_count.record_timestamp==0 && s.asset_count.validity==telemetry::Validity::unavailable &&
        s.spare_count.value==0 && s.spare_count.record_timestamp==0 && s.spare_count.validity==telemetry::Validity::unavailable &&
        s.retired_asset_count.value==0 && s.retired_asset_count.record_timestamp==0 && s.retired_asset_count.validity==telemetry::Validity::unavailable &&
        s.inventory_revision.value==0 && s.inventory_revision.record_timestamp==0 && s.inventory_revision.validity==telemetry::Validity::unavailable &&
        s.missing_asset_count.value==0 && s.missing_asset_count.record_timestamp==0 && s.missing_asset_count.validity==telemetry::Validity::unavailable &&
        s.checked_asset_count.value==0 && s.checked_asset_count.record_timestamp==0 && s.checked_asset_count.validity==telemetry::Validity::unavailable &&
        s.component_record_count.value==0 && s.component_record_count.record_timestamp==0 && s.component_record_count.validity==telemetry::Validity::unavailable &&
        s.supplier_record_count.value==0 && s.supplier_record_count.record_timestamp==0 && s.supplier_record_count.validity==telemetry::Validity::unavailable &&
        s.warranty_record_count.value==0 && s.warranty_record_count.record_timestamp==0 && s.warranty_record_count.validity==telemetry::Validity::unavailable &&
        s.inventory_audit_count.value==0 && s.inventory_audit_count.record_timestamp==0 && s.inventory_audit_count.validity==telemetry::Validity::unavailable &&
        s.battery_inspection_count.value==0 && s.battery_inspection_count.record_timestamp==0 && s.battery_inspection_count.validity==telemetry::Validity::unavailable &&
        s.battery_service_count.value==0 && s.battery_service_count.record_timestamp==0 && s.battery_service_count.validity==telemetry::Validity::unavailable &&
        s.battery_replacement_count.value==0 && s.battery_replacement_count.record_timestamp==0 && s.battery_replacement_count.validity==telemetry::Validity::unavailable &&
        s.charger_inspection_count.value==0 && s.charger_inspection_count.record_timestamp==0 && s.charger_inspection_count.validity==telemetry::Validity::unavailable &&
        s.charger_service_count.value==0 && s.charger_service_count.record_timestamp==0 && s.charger_service_count.validity==telemetry::Validity::unavailable &&
        s.electrical_report_count.value==0 && s.electrical_report_count.record_timestamp==0 && s.electrical_report_count.validity==telemetry::Validity::unavailable &&
        s.battery_report_count.value==0 && s.battery_report_count.record_timestamp==0 && s.battery_report_count.validity==telemetry::Validity::unavailable &&
        s.energy_audit_count.value==0 && s.energy_audit_count.record_timestamp==0 && s.energy_audit_count.validity==telemetry::Validity::unavailable &&
        s.battery_archive_count.value==0 && s.battery_archive_count.record_timestamp==0 && s.battery_archive_count.validity==telemetry::Validity::unavailable &&
        s.charger_archive_count.value==0 && s.charger_archive_count.record_timestamp==0 && s.charger_archive_count.validity==telemetry::Validity::unavailable &&
        s.structure_inspection_count.value==0 && s.structure_inspection_count.record_timestamp==0 && s.structure_inspection_count.validity==telemetry::Validity::unavailable &&
        s.structure_repair_count.value==0 && s.structure_repair_count.record_timestamp==0 && s.structure_repair_count.validity==telemetry::Validity::unavailable &&
        s.fastener_inspection_count.value==0 && s.fastener_inspection_count.record_timestamp==0 && s.fastener_inspection_count.validity==telemetry::Validity::unavailable &&
        s.enclosure_inspection_count.value==0 && s.enclosure_inspection_count.record_timestamp==0 && s.enclosure_inspection_count.validity==telemetry::Validity::unavailable &&
        s.enclosure_repair_count.value==0 && s.enclosure_repair_count.record_timestamp==0 && s.enclosure_repair_count.validity==telemetry::Validity::unavailable &&
        s.corrosion_report_count.value==0 && s.corrosion_report_count.record_timestamp==0 && s.corrosion_report_count.validity==telemetry::Validity::unavailable &&
        s.surface_report_count.value==0 && s.surface_report_count.record_timestamp==0 && s.surface_report_count.validity==telemetry::Validity::unavailable &&
        s.seal_report_count.value==0 && s.seal_report_count.record_timestamp==0 && s.seal_report_count.validity==telemetry::Validity::unavailable &&
        s.structural_archive_count.value==0 && s.structural_archive_count.record_timestamp==0 && s.structural_archive_count.validity==telemetry::Validity::unavailable &&
        s.inspection_photo_count.value==0 && s.inspection_photo_count.record_timestamp==0 && s.inspection_photo_count.validity==telemetry::Validity::unavailable &&
        s.communication_asset_count.value==0 && s.communication_asset_count.record_timestamp==0 && s.communication_asset_count.validity==telemetry::Validity::unavailable &&
        s.communication_inspection_count.value==0 && s.communication_inspection_count.record_timestamp==0 && s.communication_inspection_count.validity==telemetry::Validity::unavailable &&
        s.communication_repair_count.value==0 && s.communication_repair_count.record_timestamp==0 && s.communication_repair_count.validity==telemetry::Validity::unavailable &&
        s.cable_inspection_count.value==0 && s.cable_inspection_count.record_timestamp==0 && s.cable_inspection_count.validity==telemetry::Validity::unavailable &&
        s.connector_inspection_count.value==0 && s.connector_inspection_count.record_timestamp==0 && s.connector_inspection_count.validity==telemetry::Validity::unavailable &&
        s.antenna_inspection_count.value==0 && s.antenna_inspection_count.record_timestamp==0 && s.antenna_inspection_count.validity==telemetry::Validity::unavailable &&
        s.communication_report_count.value==0 && s.communication_report_count.record_timestamp==0 && s.communication_report_count.validity==telemetry::Validity::unavailable &&
        s.communication_archive_count.value==0 && s.communication_archive_count.record_timestamp==0 && s.communication_archive_count.validity==telemetry::Validity::unavailable &&
        s.cable_replacement_count.value==0 && s.cable_replacement_count.record_timestamp==0 && s.cable_replacement_count.validity==telemetry::Validity::unavailable &&
        s.connector_replacement_count.value==0 && s.connector_replacement_count.record_timestamp==0 && s.connector_replacement_count.validity==telemetry::Validity::unavailable &&
        s.payload_asset_count.value==0 && s.payload_asset_count.record_timestamp==0 && s.payload_asset_count.validity==telemetry::Validity::unavailable &&
        s.payload_inspection_count.value==0 && s.payload_inspection_count.record_timestamp==0 && s.payload_inspection_count.validity==telemetry::Validity::unavailable &&
        s.payload_repair_count.value==0 && s.payload_repair_count.record_timestamp==0 && s.payload_repair_count.validity==telemetry::Validity::unavailable &&
        s.payload_replacement_count.value==0 && s.payload_replacement_count.record_timestamp==0 && s.payload_replacement_count.validity==telemetry::Validity::unavailable &&
        s.payload_service_count.value==0 && s.payload_service_count.record_timestamp==0 && s.payload_service_count.validity==telemetry::Validity::unavailable &&
        s.payload_report_count.value==0 && s.payload_report_count.record_timestamp==0 && s.payload_report_count.validity==telemetry::Validity::unavailable &&
        s.payload_archive_count.value==0 && s.payload_archive_count.record_timestamp==0 && s.payload_archive_count.validity==telemetry::Validity::unavailable &&
        s.payload_accessory_count.value==0 && s.payload_accessory_count.record_timestamp==0 && s.payload_accessory_count.validity==telemetry::Validity::unavailable &&
        s.payload_warranty_count.value==0 && s.payload_warranty_count.record_timestamp==0 && s.payload_warranty_count.validity==telemetry::Validity::unavailable &&
        s.payload_audit_count.value==0 && s.payload_audit_count.record_timestamp==0 && s.payload_audit_count.validity==telemetry::Validity::unavailable &&
        s.fault_report_count.value==0 && s.fault_report_count.record_timestamp==0 && s.fault_report_count.validity==telemetry::Validity::unavailable &&
        s.fault_review_count.value==0 && s.fault_review_count.record_timestamp==0 && s.fault_review_count.validity==telemetry::Validity::unavailable &&
        s.fault_closed_count.value==0 && s.fault_closed_count.record_timestamp==0 && s.fault_closed_count.validity==telemetry::Validity::unavailable &&
        s.fault_open_count.value==0 && s.fault_open_count.record_timestamp==0 && s.fault_open_count.validity==telemetry::Validity::unavailable &&
        s.fault_duplicate_count.value==0 && s.fault_duplicate_count.record_timestamp==0 && s.fault_duplicate_count.validity==telemetry::Validity::unavailable &&
        s.fault_archive_count.value==0 && s.fault_archive_count.record_timestamp==0 && s.fault_archive_count.validity==telemetry::Validity::unavailable &&
        s.corrective_action_count.value==0 && s.corrective_action_count.record_timestamp==0 && s.corrective_action_count.validity==telemetry::Validity::unavailable &&
        s.preventive_action_count.value==0 && s.preventive_action_count.record_timestamp==0 && s.preventive_action_count.validity==telemetry::Validity::unavailable &&
        s.audit_finding_count.value==0 && s.audit_finding_count.record_timestamp==0 && s.audit_finding_count.validity==telemetry::Validity::unavailable &&
        s.audit_closed_count.value==0 && s.audit_closed_count.record_timestamp==0 && s.audit_closed_count.validity==telemetry::Validity::unavailable &&
        s.session_record_count.value==0 && s.session_record_count.record_timestamp==0 && s.session_record_count.validity==telemetry::Validity::unavailable &&
        s.imported_record_count.value==0 && s.imported_record_count.record_timestamp==0 && s.imported_record_count.validity==telemetry::Validity::unavailable &&
        s.exported_record_count.value==0 && s.exported_record_count.record_timestamp==0 && s.exported_record_count.validity==telemetry::Validity::unavailable &&
        s.rejected_import_count.value==0 && s.rejected_import_count.record_timestamp==0 && s.rejected_import_count.validity==telemetry::Validity::unavailable &&
        s.archive_record_count.value==0 && s.archive_record_count.record_timestamp==0 && s.archive_record_count.validity==telemetry::Validity::unavailable &&
        s.archive_batch_count.value==0 && s.archive_batch_count.record_timestamp==0 && s.archive_batch_count.validity==telemetry::Validity::unavailable &&
        s.report_export_count.value==0 && s.report_export_count.record_timestamp==0 && s.report_export_count.validity==telemetry::Validity::unavailable &&
        s.history_review_count.value==0 && s.history_review_count.record_timestamp==0 && s.history_review_count.validity==telemetry::Validity::unavailable &&
        s.history_revision.value==0 && s.history_revision.record_timestamp==0 && s.history_revision.validity==telemetry::Validity::unavailable &&
        s.history_note_count.value==0 && s.history_note_count.record_timestamp==0 && s.history_note_count.validity==telemetry::Validity::unavailable;
}
}
