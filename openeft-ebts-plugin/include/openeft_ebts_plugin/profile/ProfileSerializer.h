#pragma once
#include <openeft_ebts_plugin/ebts/ebts.h>
#include <openeft_ebts_plugin/rules/data.h>
#include <yaml-cpp/node/convert.h>
#include <yaml-cpp/yaml.h>

#include <new>  // For placement new
#include <set>
#include <string>
#include <vector>

namespace YAML {

    // --- Helper for Enum/Int conversion ---
    template <typename T>
    inline T as_enum(const Node& node) {
        return static_cast<T>(node.as<int>());
    }

    // --- ValueConstraint ---
    template <>
    struct convert<ebts::ValueConstraint> {
        static Node encode(const ebts::ValueConstraint& rhs) {
            Node n;
            n["op"] = static_cast<int>(rhs.op);
            n["numeric_value"] = rhs.numeric_value;
            n["allowed_values"] = std::vector<std::string>(
                rhs.allowed_values.begin(), rhs.allowed_values.end());
            n["pattern"] = rhs.pattern;
            return n;
        }
        static bool decode(const Node& n, ebts::ValueConstraint& rhs) {
            rhs.op = as_enum<ebts::COMPARISON_OP>(n["op"]);
            rhs.numeric_value = n["numeric_value"].as<int64_t>();
            auto vals = n["allowed_values"].as<std::vector<std::string>>();
            rhs.allowed_values =
                std::set<std::string>(vals.begin(), vals.end());
            rhs.pattern = n["pattern"].as<std::string>();
            return true;
        }
    };

    // --- ItemRule ---
    template <>
    struct convert<ebts::ItemRule> {
        static Node encode(const ebts::ItemRule& rhs) {
            Node n;
            n["type"] = static_cast<int>(rhs.type);
            n["presence"] = static_cast<int>(rhs.presence);
            n["min_length"] = rhs.min_length;
            n["max_length"] = rhs.max_length;
            std::vector<ebts::ValueConstraint> cons;
            for (uint32_t i = 0; i < rhs.constraint_count; ++i)
                cons.push_back(rhs.constraints[i]);
            n["constraints"] = cons;
            return n;
        }
        static bool decode(const Node& n, ebts::ItemRule& rhs) {
            rhs.type = as_enum<ebts::VALUE_TYPE>(n["type"]);
            rhs.presence = as_enum<ebts::RULE_PRESENCE>(n["presence"]);
            rhs.min_length = n["min_length"].as<uint32_t>();
            rhs.max_length = n["max_length"].as<uint32_t>();
            auto cons =
                n["constraints"].as<std::vector<ebts::ValueConstraint>>();
            rhs.constraint_count = cons.size();
            auto* ptr = (ebts::ValueConstraint*)operator new[](
                sizeof(ebts::ValueConstraint) * rhs.constraint_count);
            for (size_t i = 0; i < rhs.constraint_count; ++i)
                new (&ptr[i]) ebts::ValueConstraint(cons[i]);
            rhs.constraints = ptr;
            return true;
        }
    };

    // --- SubfieldRule ---
    template <>
    struct convert<ebts::SubfieldRule> {
        static Node encode(const ebts::SubfieldRule& rhs) {
            Node n;
            n["subfield_id"] = rhs.subfield_id;
            n["presence"] = static_cast<int>(rhs.presence);
            std::vector<ebts::ItemRule> items;
            for (uint32_t i = 0; i < rhs.item_count; ++i)
                items.push_back(rhs.items[i]);
            n["items"] = items;
            return n;
        }
        static bool decode(const Node& n, ebts::SubfieldRule& rhs) {
            rhs.subfield_id = n["subfield_id"].as<uint16_t>();
            rhs.presence = as_enum<ebts::RULE_PRESENCE>(n["presence"]);
            auto items = n["items"].as<std::vector<ebts::ItemRule>>();
            rhs.item_count = items.size();
            auto* ptr = (ebts::ItemRule*)operator new[](sizeof(ebts::ItemRule) *
                                                        rhs.item_count);
            for (size_t i = 0; i < rhs.item_count; ++i)
                new (&ptr[i]) ebts::ItemRule(items[i]);
            rhs.items = ptr;
            return true;
        }
    };

    // --- FieldRule (The Big One) ---
    template <>
    struct convert<ebts::FieldRule> {
        static Node encode(const ebts::FieldRule& rhs) {
            Node n;
            n["record_type"] = rhs.record_type;
            n["field_id"] = rhs.field_id;
            n["presence"] = static_cast<int>(rhs.presence);
            n["type"] = static_cast<int>(rhs.type);
            n["min_occurs"] = rhs.min_occurs;
            n["max_occurs"] = rhs.max_occurs;

            std::vector<ebts::SubfieldRule> subs;
            for (uint32_t i = 0; i < rhs.subfield_count; ++i)
                subs.push_back(rhs.subfields[i]);
            n["subfields"] = subs;
            return n;
        }
        static bool decode(const Node& n, ebts::FieldRule& rhs) {
            rhs.record_type = n["record_type"].as<uint16_t>();
            rhs.field_id = n["field_id"].as<uint16_t>();
            rhs.presence = as_enum<ebts::RULE_PRESENCE>(n["presence"]);
            rhs.type = as_enum<ebts::VALUE_TYPE>(n["type"]);
            rhs.min_occurs = n["min_occurs"].as<uint32_t>();
            rhs.max_occurs = n["max_occurs"].as<uint32_t>();

            auto subs = n["subfields"].as<std::vector<ebts::SubfieldRule>>();
            rhs.subfield_count = subs.size();
            auto* ptr = (ebts::SubfieldRule*)operator new[](
                sizeof(ebts::SubfieldRule) * rhs.subfield_count);
            for (size_t i = 0; i < rhs.subfield_count; ++i)
                new (&ptr[i]) ebts::SubfieldRule(subs[i]);
            rhs.subfields = ptr;
            return true;
        }
    };
    // --- 7. RecordRule (Crucial: Must be before TransactionRule) ---
    template <>
    struct convert<ebts::RecordRule> {
        static Node encode(const ebts::RecordRule& rhs) {
            Node n;
            n["record_type"] = rhs.record_type;
            std::vector<ebts::FieldRule> fields;
            for (uint32_t i = 0; i < rhs.field_count; ++i)
                fields.push_back(rhs.fields[i]);
            n["fields"] = fields;
            return n;
        }
        static bool decode(const Node& n, ebts::RecordRule& rhs) {
            rhs.record_type = n["record_type"].as<uint16_t>();
            auto fields = n["fields"].as<std::vector<ebts::FieldRule>>();
            rhs.field_count = fields.size();
            auto* ptr = (ebts::FieldRule*)operator new[](
                sizeof(ebts::FieldRule) * rhs.field_count);
            for (size_t i = 0; i < rhs.field_count; ++i)
                new (&ptr[i]) ebts::FieldRule(fields[i]);
            rhs.fields = ptr;
            return true;
        }
    };

    // --- TransactionRule ---
    template <>
    struct convert<ebts::TransactionRule> {
        static Node encode(const ebts::TransactionRule& rhs) {
            Node n;
            n["name"] = rhs.name;
            std::vector<ebts::RecordRule> recs;
            for (uint32_t i = 0; i < rhs.record_count; ++i)
                recs.push_back(rhs.records[i]);
            n["records"] = recs;
            return n;
        }
        static bool decode(const Node& n, ebts::TransactionRule& rhs) {
            rhs.name = n["name"].as<std::string>();
            auto recs = n["records"].as<std::vector<ebts::RecordRule>>();
            rhs.record_count = recs.size();
            auto* ptr = (ebts::RecordRule*)operator new[](
                sizeof(ebts::RecordRule) * rhs.record_count);
            for (size_t i = 0; i < rhs.record_count; ++i)
                new (&ptr[i]) ebts::RecordRule(recs[i]);
            rhs.records = ptr;
            return true;
        }
    };

    template <>
    struct convert<OpenEFT::rules::CompiledTransactionRuleSet> {
        static Node encode(
            const OpenEFT::rules::CompiledTransactionRuleSet& rhs) {
            Node node;
            // Encode the primary transaction rule
            node["transaction"] = rhs.tx;
            node["records"] = rhs.records;
            // We serialize the owning storage so we can reconstruct the
            // pointers on load
            return node;
        }

        static bool decode(const Node& node,
                           OpenEFT::rules::CompiledTransactionRuleSet& rhs) {
            if (!node.IsMap())
                return false;
            rhs.tx = node["transaction"].as<ebts::TransactionRule>();
            rhs.records =
                node["records"].as<std::vector<ebts::RecordRule>>();
            // Re-link internal pointers if tx.records depends on
            // indices/addresses
            return true;
        }
    };
}  // namespace YAML

namespace OpenEFT::rules {
#include <iostream>

    inline static void SaveRule(const std::filesystem::path& file_path,
                                const CompiledTransactionRuleSet& rule) {
        std::ofstream fout(file_path);
        std::cout << "Saving Rules To: " << file_path.string() << "\n";
        if (!fout.is_open()) {
            std::cout << "FAILED TO OPEN FILE: " << file_path << "\n";
            return;
        }

        YAML::Node node = YAML::Node(rule);
        fout << node;
    }
    inline static void SaveRules(
        const std::filesystem::path& output,
        const std::unordered_map<std::string, CompiledTransactionRuleSet>&
            rules) {
        for (const auto& [name, rule] : rules) {
            std::cout << "Saving Rule: " << name << "\n";
            SaveRule(output / (name + ".yaml"), rule);
        }
    }

}  // namespace OpenEFT::rules
