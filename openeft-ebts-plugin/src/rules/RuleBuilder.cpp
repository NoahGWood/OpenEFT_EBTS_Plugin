#include <openeft_ebts_plugin/rules/RuleBuilder.h>
#include <openeft_ebts_plugin/rules/helpers.h>

#include <algorithm>
#include <cassert>
#include <iostream>

// Bring in your PresenceDB / PresenceKey etc
// #include "presence_db.h"  (whatever file you end up splitting into)

namespace OpenEFT::rules {

    TransactionRuleBuilder::TransactionRuleBuilder(
        const nxsd::SchemaRegistry& reg,
        const nxsd::AnnotationStore<EbtsFieldAnnotation>& ebts_ann,
        const PresenceDB& presence, BuilderConfig cfg)
        : m_Reg(reg), m_Ann(ebts_ann), m_Presence(presence), m_Cfg(cfg) {}

    uint32_t TransactionRuleBuilder::TotalTemplates(std::string_view tx) const {
        // adapt to your PresenceDB structure
        auto it = m_Presence.template_counts.find(std::string(tx));
        if (it == m_Presence.template_counts.end())
            return 0;
        return it->second;
    }

    bool TransactionRuleBuilder::HasConfidence(uint32_t total_templates) const {
        return total_templates >= m_Cfg.confidence_min_templates;
    }

    uint32_t TransactionRuleBuilder::SeenCount(std::string_view tx,
                                               uint16_t record_type,
                                               std::string_view ebts_id) const {
        // adapt to your PresenceDB structure
        auto itTx = m_Presence.by_transaction.find(std::string(tx));
        if (itTx == m_Presence.by_transaction.end())
            return 0;

        PresenceKey key{static_cast<int>(record_type), std::string(ebts_id)};
        auto itField = itTx->second.find(key);
        if (itField == itTx->second.end())
            return 0;
        return itField->second.seen_count;
    }

    ebts::RULE_PRESENCE TransactionRuleBuilder::InferPresence(
        std::string_view tx, const nxsd::ElementNode& el, uint16_t record_type,
        std::string_view ebts_id) const {
        const bool xsd_required = (el.min_occurs > 0);

        uint32_t total = TotalTemplates(tx);
        uint32_t seen = SeenCount(tx, record_type, ebts_id);

        if (xsd_required) {
            return ebts::RULE_PRESENCE::MANDATORY;
        }

        if (!HasConfidence(total)) {
            // low evidence, don’t over-claim
            return ebts::RULE_PRESENCE::OPTIONAL;
        }

        if (m_Cfg.allow_soft_mandatory_upgrade && seen == total) {
            return ebts::RULE_PRESENCE::MANDATORY;
        }

        if (m_Cfg.allow_forbidden_from_templates && seen == 0) {
            return ebts::RULE_PRESENCE::FORBIDDEN;
        }

        return ebts::RULE_PRESENCE::OPTIONAL;
    }

    std::vector<const nxsd::ElementNode*>
    TransactionRuleBuilder::CollectElementsForRecord(
        uint16_t record_type) const {
        std::vector<const nxsd::ElementNode*> out;

        // v1 “broad scan”: iterate all type nodes and their elements,
        // pick those that have EBTS annotation matching record_type.
        // Later: restrict to the record’s specific complex type / subtree.
        for (const auto& [typeName, typeNode] : m_Reg.types) {
            (void)typeName;
            // std::cout << "Collecting Element For Record: "
            //   << typeName.ns + ":" + typeName.local << "\n";
            for (const auto& el : typeNode.elements) {
                nxsd::SchemaNodeRef ref{nxsd::SCHEMA_NODE_KIND::ELEMENT,
                                        el.name};
                // std::cout << "Found Element: "
                //   << el.name.ns + ":" + el.name.local << "\n";
                const auto* ann = m_Ann.Get(ref);
                if (!ann) {
                    // std::cout << "m_Ann.Get(ref) is null!\n";
                    continue;
                }
                if (static_cast<uint16_t>(ann->record_type) != record_type)
                    continue;
                out.push_back(&el);
            }
        }

        // Optional: sort stable for deterministic emission
        std::sort(out.begin(), out.end(),
                  [](const nxsd::ElementNode* a, const nxsd::ElementNode* b) {
                      return (a->name.ns < b->name.ns) ||
                             (a->name.ns == b->name.ns &&
                              a->name.local < b->name.local);
                  });

        return out;
    }

    ebts::VALUE_TYPE TransactionRuleBuilder::MapValueType(
        const nxsd::ResolvedType& rt) const {
        using PK = nxsd::PrimitiveKind;
        switch (rt.primitive) {
            case PK::String:
                return ebts::VALUE_TYPE::STRING;
            case PK::Integer:
                return ebts::VALUE_TYPE::INTEGER;
            case PK::Decimal:
                return ebts::VALUE_TYPE::FLOAT;
            case PK::Boolean:
                return ebts::VALUE_TYPE::BOOL;
            case PK::Date:
                return ebts::VALUE_TYPE::DATE;
            case PK::DateTime:
                return ebts::VALUE_TYPE::DATE_TIME;
            case PK::HexBinary:
                return ebts::VALUE_TYPE::HEX_BINARY;
            case PK::Base64Binary:
                return ebts::VALUE_TYPE::B64_BINARY;
            default:
                return ebts::VALUE_TYPE::STRING;
        }
        return ebts::VALUE_TYPE::STRING;
    }

    ebts::CHAR_ENCODING TransactionRuleBuilder::MapEncoding(
        const nxsd::ResolvedType& rt) const {
        // TODO: infer from type. Most EBTS strings will be UTF-8.
        return ebts::CHAR_ENCODING::UTF8;
    }

    void TransactionRuleBuilder::ExtractLengthFacets(
        const nxsd::QName& type, ebts::FieldRule& field) const {
        field.min_length = 0;
        field.max_length = 0;

        auto facets = nxsd::ResolveFacets(type, m_Reg.types);
        if (!facets)
            return;

        if (facets->min_length && *facets->min_length > 0)
            field.min_length = static_cast<uint32_t>(*facets->min_length);

        if (facets->max_length && *facets->max_length > 0)
            field.max_length = static_cast<uint32_t>(*facets->max_length);
    }

    void TransactionRuleBuilder::ExtractOccurs(const nxsd::ElementNode& el,
                                               uint32_t& out_min,
                                               uint32_t& out_max) const {
        out_min = static_cast<uint32_t>(el.min_occurs);
        if (el.max_occurs < 0) {
            out_max = UINT32_MAX;  // treat unbounded as max uint
        } else {
            out_max = static_cast<uint32_t>(el.max_occurs);
        }
    }

    std::vector<ebts::ValueConstraint>
    TransactionRuleBuilder::ExtractValueConstraints(
        const nxsd::ElementNode& el) const {
        std::vector<ebts::ValueConstraint> out;

        auto rt = nxsd::ResolveType(el.type, m_Reg);
        if (rt.is_complex) {
            return out;  // No value constraitns on complex types
        }
        // -------------------------
        // ENUMERATION
        // -------------------------
        if (rt.enums && !rt.enums->options.empty()) {
            ebts::ValueConstraint vc{};
            vc.op = ebts::COMPARISON_OP::IN_SET;
            for (const auto& opt : rt.enums->options) {
                vc.allowed_values.emplace(opt);
            }
            out.push_back(std::move(vc));
        }

        if (rt.primitive == nxsd::PrimitiveKind::Integer ||
            rt.primitive == nxsd::PrimitiveKind::Decimal) {
            auto facets = nxsd::ResolveFacets(el.name, m_Reg.types);
            if (!facets) {
                return out;
            }
            // -------------------------
            // MIN INCLUSIVE
            // -------------------------
            if (facets->min_inclusive) {
                ebts::ValueConstraint vc{};
                vc.op = ebts::COMPARISON_OP::GREATER_EQUAL;
                vc.numeric_value = *facets->min_inclusive;
                out.push_back(std::move(vc));
            }

            // -------------------------
            // MAX INCLUSIVE
            // -------------------------
            if (facets->max_inclusive) {
                ebts::ValueConstraint vc{};
                vc.op = ebts::COMPARISON_OP::LESS_EQUAL;
                vc.numeric_value = *facets->max_inclusive;
                out.push_back(std::move(vc));
            }
        }
        // -------------------------
        // PATTERN (optional later)
        // -------------------------
        // if(rt.pattern) {
        //     ebts::ValueConstraint vc{};
        //     vc.op = ebts::COMPARISON_OP::MATCH_REGEX;
        //     vc.regex = rt.pattern->regex;
        //     out.push_back(std::move(vc));
        // }
        
        return out;
    }

    CompiledTransactionRuleSet TransactionRuleBuilder::Build(
        std::string_view tx_code, uint16_t tx_type_id,
        uint16_t domain_id) const {
        CompiledTransactionRuleSet out;
        out.tx.name = tx_code;
        out.tx.transaction_type = tx_type_id;
        out.tx.domain_id = domain_id;
        out.tx.unknown_field_policy = ebts::UNKNOWN_FIELD_POLICY::WARN;

        // -------------------------
        // Determine record types used in this TX (from presence evidence)
        // -------------------------
        std::vector<uint16_t> record_types;

        auto itTx = m_Presence.by_transaction.find(std::string(tx_code));
        if (itTx != m_Presence.by_transaction.end()) {
            for (const auto& [key, stats] : itTx->second) {
                if (stats.seen_count == 0) {
                    if (!m_Cfg.allow_forbidden_from_templates)
                        continue;
                }
                record_types.push_back(static_cast<uint16_t>(key.record_type));
            }
        }

        std::sort(record_types.begin(), record_types.end());
        record_types.erase(
            std::unique(record_types.begin(), record_types.end()),
            record_types.end());

        // No records in TX should short circuit
        if (record_types.empty()) {
            // Leave everything empty and null-safe
            out.tx.records = nullptr;
            out.tx.record_count = 0;
            out.tx.record_sets = nullptr;
            out.tx.record_set_count = 0;
            out.tx.field_groups = nullptr;
            out.tx.field_group_count = 0;
            out.tx.link_rules = nullptr;
            out.tx.link_rule_count = 0;
            out.tx.conditional_constraints = nullptr;
            out.tx.conditional_constraint_count = 0;
            out.tx.semantic_rules = nullptr;
            out.tx.semantic_rule_count = 0;
            return out;
        }

        // -------------------------
        // Build RecordRules + FieldRules from schema
        // -------------------------
        out.records.reserve(record_types.size());
        out.record_fields.reserve(record_types.size());
        // std::cout << "Num Record Types: " << record_types.size() << "\n";

        for (uint16_t rt : record_types) {
            ebts::RecordRule rr{};
            rr.record_type = rt;
            rr.min_occurs = 0;
            rr.max_occurs = 0;
            rr.applies_when = nullptr;
            rr.dependencies = nullptr;
            rr.dependency_count = 0;

            auto elements = CollectElementsForRecord(rt);
            auto itTx = m_Presence.by_transaction.find(std::string(tx_code));
            if (itTx != m_Presence.by_transaction.end()) {
                auto& presence_map = itTx->second;

                std::erase_if(elements, [&](const nxsd::ElementNode* el) {
                    nxsd::SchemaNodeRef ref{nxsd::SCHEMA_NODE_KIND::ELEMENT,
                                            el->name};
                    const auto* ann = m_Ann.Get(ref);
                    if (!ann)
                        return true;

                    auto parsed = ParseEbtsId(ann->ebts_id);
                    if (!parsed)
                        return true;

                    PresenceKey key{static_cast<int>(parsed->record_type),
                                    ann->ebts_id};

                    return presence_map.find(key) == presence_map.end();
                });
            }

            std::vector<ebts::FieldRule> fields;
            fields.reserve(elements.size());

            // Also store constraints per-field if you want stable backing
            for (const nxsd::ElementNode* el : elements) {
                nxsd::SchemaNodeRef ref{nxsd::SCHEMA_NODE_KIND::ELEMENT,
                                        el->name};
                // std::cout << "LOOKUP el.name.local = '" << el->name.local
                //           << "'\n";
                // std::cout << "  -> found? " << (m_Ann.Get(ref) != nullptr)
                //           << "\n";
                const auto* ann = m_Ann.Get(ref);
                if (!ann)
                    continue;

                // Convert EBTS id -> numeric field_id
                auto parsed = ParseEbtsId(ann->ebts_id);
                if (!parsed)
                    continue;

                ebts::FieldRule fr{};
                fr.record_type = rt;
                fr.field_id = parsed->field_id;

                if (ann->requirement == ebts::RULE_PRESENCE::UNKNOWN) {
                    fr.presence = InferPresence(tx_code, *el, rt, ann->ebts_id);
                } else {
                    fr.presence = ann->requirement;
                }
                fr.presence_condition =
                    nullptr;  // v1: no inferred condition groups

                // std::cout << "Element " << el->name.ns << ":" <<
                // el->name.local
                        //   << " has type " << el->type.ns << ":"
                        //   << el->type.local << "\n";
                auto type = nxsd::ResolveType(el->type, m_Reg);
                fr.type = MapValueType(type);
                fr.encoding = MapEncoding(type);
                ExtractLengthFacets(el->type, fr);
                if(type.primitive == nxsd::PrimitiveKind::HexBinary){
                    fr.min_length *=2;
                    fr.max_length*=2;
                }

                // std::cout << "FR after assign minLen=" << fr.min_length
                //   << " maxLen=" << fr.max_length << "\n";
                // std::cout << "MIN:" << fr.min_length
                //   << ", MAX:" << fr.max_length << "\n";
                ExtractOccurs(*el, fr.min_occurs, fr.max_occurs);

                // Override based on EBTS comments
                if (ann->min_occurs != 0) {
                    fr.min_occurs = ann->min_occurs;
                }
                if (ann->max_occurs != 0) {
                    fr.max_occurs = ann->max_occurs;
                }

                fr.subfields = nullptr;
                fr.subfield_count = 0;

                auto constraints = ExtractValueConstraints(*el);
                if (!constraints.empty()) {
                    out.field_constraints.push_back(std::move(constraints));
                    auto& store = out.field_constraints.back();
                    fr.constraints = store.data();
                    fr.constraint_count = static_cast<uint32_t>(store.size());
                } else {
                    fr.constraints = nullptr;
                    fr.constraint_count = 0;
                }

                // std::cout << "Adding RT " << rt << " FID " << fr.field_id
                //           << " for TX " << tx_code << "\n";
                fields.push_back(fr);
            }

            // Deterministic ordering: by field_id
            std::sort(fields.begin(), fields.end(),
                      [](const ebts::FieldRule& a, const ebts::FieldRule& b) {
                          return a.field_id < b.field_id;
                      });
            // Remove dups
            fields.erase(std::unique(fields.begin(), fields.end(),
                                     [](const ebts::FieldRule& a,
                                        const ebts::FieldRule& b) {
                                         return a.field_id == b.field_id;
                                     }),
                         fields.end());

            out.record_fields.push_back(std::move(fields));
            rr.fields = out.record_fields.back().data();
            rr.field_count =
                static_cast<uint32_t>(out.record_fields.back().size());

            out.records.push_back(rr);
        }

        out.tx.record_count = static_cast<uint32_t>(out.records.size());
        out.tx.records = out.tx.record_count ? out.records.data() : nullptr;

        // -------------------------
        // RecordSetRule (v1): single set capturing total record min/max
        // -------------------------
        if (!record_types.empty()) {
            ebts::RecordSetRule rs{};
            out.record_set_record_types.push_back(record_types);
            auto& v = out.record_set_record_types.back();

            rs.record_types = v.data();
            rs.count = static_cast<uint32_t>(v.size());
            rs.min_total = 0;
            rs.max_total = 0;

            out.record_sets.push_back(rs);
            out.tx.record_sets = out.record_sets.data();
            out.tx.record_set_count =
                static_cast<uint32_t>(out.record_sets.size());
        } else {
            out.tx.record_sets = nullptr;
            out.tx.record_set_count = 0;
        }

        // -------------------------
        // v1: leave the rest empty
        // -------------------------
        out.tx.field_groups = nullptr;
        out.tx.field_group_count = 0;

        out.tx.link_rules = nullptr;
        out.tx.link_rule_count = 0;

        out.tx.conditional_constraints = nullptr;
        out.tx.conditional_constraint_count = 0;

        out.tx.semantic_rules = nullptr;
        out.tx.semantic_rule_count = 0;

        return out;
    }

}  // namespace OpenEFT::rules