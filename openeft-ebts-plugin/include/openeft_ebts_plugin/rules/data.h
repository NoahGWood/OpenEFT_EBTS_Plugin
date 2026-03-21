#pragma once
#include <nnist/nnist.h>
#include <nxsd/nxsd.h>
#include <openeft_ebts_plugin/ebts/ebts.h>
#include <optional>
#include <string>

/*
    EBTS / ANSI-NIST Rule Parsing Models
    ------------------------------------
    This header defines a schema used by RuleBuilder for walking
    the XSD/XML files from IEPD EBTS specifications.
*/

namespace OpenEFT::rules {

    // A stable “compiled rule set” that owns all memory the pointers reference.
    struct CompiledTransactionRuleSet {
        ebts::TransactionRule tx{};

        // Owning storage
        std::vector<ebts::RecordRule> records;
        std::vector<std::vector<ebts::FieldRule>> record_fields;  // per record

        std::vector<ebts::RecordSetRule> record_sets;
        std::vector<std::vector<uint16_t>> record_set_record_types;

        std::vector<std::vector<ebts::ValueConstraint>>
            field_constraints;  // parallel to fields, if you want
        // You can add dependencies/groups/link_rules/etc later.

        // Keep any strings you decide to store (ideally none in POD)
        // std::vector<std::string> interned_strings;
    };

    /* ============================================================
     * Presence DB
     * ============================================================ */

    struct PresenceKey {
        int record_type;
        std::string ebts_id;

        bool operator==(const PresenceKey& o) const {
            return record_type == o.record_type && ebts_id == o.ebts_id;
        }
    };

    struct PresenceKeyHash {
        std::size_t operator()(const PresenceKey& k) const noexcept {
            return std::hash<int>()(k.record_type) ^
                   (std::hash<std::string>()(k.ebts_id) << 1);
        }
    };

    struct PresenceStats {
        uint32_t seen_count = 0;
    };

    struct PresenceDB {
        std::unordered_map<
            std::string,
            std::unordered_map<PresenceKey, PresenceStats, PresenceKeyHash>>
            by_transaction;

        std::unordered_map<std::string, uint32_t> template_counts;

        void IncrementTemplate(const std::string& tx) { template_counts[tx]++; }

        void Record(const std::string& tx, int record_type,
                    const std::string& ebts_id) {
            PresenceKey key{record_type, ebts_id};
            by_transaction[tx][key].seen_count++;
        }

        uint32_t TemplateCount(const std::string& tx) const {
            auto it = template_counts.find(tx);
            return it == template_counts.end() ? 0 : it->second;
        }

        uint32_t SeenCount(const std::string& tx, int record_type,
                           const std::string& ebts_id) const {
            auto txit = by_transaction.find(tx);
            if (txit == by_transaction.end())
                return 0;

            PresenceKey key{record_type, ebts_id};
            auto it = txit->second.find(key);
            return it == txit->second.end() ? 0 : it->second.seen_count;
        }
    };


    struct CardinalityHint {
        std::optional<uint32_t> min;
        std::optional<uint32_t> max;
    };

    struct ParsedEbtsComment {
        uint16_t record_type=0;
        uint16_t field_id=0;
        std::string ebts_id;
        std::optional<std::string> mnemonic;
        ebts::RULE_PRESENCE requirement = ebts::RULE_PRESENCE::UNKNOWN;
        CardinalityHint cardinality;
    };

    struct ParsedEbtsId {
        uint16_t record_type = 0;
        uint16_t field_id = 0;  // numeric (e.g. 16 for "2.016")
    };

    /* ============================================================
     * EBTS annotation
     * ============================================================ */

    struct EbtsFieldAnnotation {
        std::string ebts_id;  // "2.016"
        int record_type;      // 1,2,14,...
        bool optional_hint = false;
        bool repeatable = false;
        ebts::RULE_PRESENCE requirement = ebts::RULE_PRESENCE::UNKNOWN; 
        uint32_t min_occurs = 0;
        uint32_t max_occurs = 0;
    };
    using EbtsAnnotStore = nxsd::AnnotationStore<EbtsFieldAnnotation>;
}  // namespace OpenEFT::rules
