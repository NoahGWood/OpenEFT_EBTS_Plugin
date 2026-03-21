#pragma once
#include <nxsd/nxsd.h>
#include <openeft_ebts_plugin/rules/data.h>
#include <tinyxml2.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace OpenEFT::rules {

    // -----------------------------
    // Builder configuration knobs
    // -----------------------------

    struct BuilderConfig {
        uint32_t confidence_min_templates = 3;

        // If true, allow template evidence to “upgrade” OPTIONAL->MANDATORY
        // when always present.
        bool allow_soft_mandatory_upgrade = true;

        // If true, allow template evidence to mark fields FORBIDDEN when never
        // present with confidence. Many folks prefer WARN instead; your
        // validator can decide using unknown_field_policy too.
        bool allow_forbidden_from_templates = false;
    };

    // -----------------------------
    // The actual builder
    // -----------------------------

    class TransactionRuleBuilder {
      public:
        TransactionRuleBuilder(
            const nxsd::SchemaRegistry& reg,
            const nxsd::AnnotationStore<EbtsFieldAnnotation>& ebts_ann,
            const PresenceDB& presence, BuilderConfig cfg = {});

        // Build rules for a single transaction code (e.g. "FAUF")
        CompiledTransactionRuleSet Build(std::string_view tx_code,
                                         uint16_t tx_type_id,
                                         uint16_t domain_id) const;

      private:
        const nxsd::SchemaRegistry& m_Reg;
        const nxsd::AnnotationStore<EbtsFieldAnnotation>& m_Ann;
        const PresenceDB& m_Presence;
        BuilderConfig m_Cfg;

      private:
        // --- Presence / evidence helpers
        uint32_t TotalTemplates(std::string_view tx) const;
        uint32_t SeenCount(std::string_view tx, uint16_t record_type,
                           std::string_view ebts_id) const;
        bool HasConfidence(uint32_t total_templates) const;

        ebts::RULE_PRESENCE InferPresence(std::string_view tx,
                                          const nxsd::ElementNode& el,
                                          uint16_t record_type,
                                          std::string_view ebts_id) const;

        // --- Schema extraction helpers
        ebts::VALUE_TYPE MapValueType(const nxsd::ResolvedType& rt) const;
        ebts::CHAR_ENCODING MapEncoding(const nxsd::ResolvedType& rt) const;

        void ExtractLengthFacets(const nxsd::QName& type, ebts::FieldRule& field) const;

        void ExtractOccurs(const nxsd::ElementNode& el,
                           uint32_t& out_min_occurs,
                           uint32_t& out_max_occurs) const;

        std::vector<ebts::ValueConstraint> ExtractValueConstraints(
            const nxsd::ElementNode& el) const;

        // Find all EBTS-annotated schema elements for a given record_type.
        // You may want to restrict to the record’s complexType subtree later;
        // v1 can be “best effort”.
        std::vector<const nxsd::ElementNode*> CollectElementsForRecord(
            uint16_t record_type) const;
    };

}  // namespace OpenEFT::rules