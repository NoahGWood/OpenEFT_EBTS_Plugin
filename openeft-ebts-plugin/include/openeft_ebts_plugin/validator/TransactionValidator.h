#pragma once
#include <nnist/nnist.h>
#include <openeft_ebts_plugin/rules/data.h>
#include <openeft_ebts_plugin/validator/DocumentView.h>
#include <openeft_ebts_plugin/validator/data.h>

namespace OpenEFT::validator {

    struct Options {
        bool validate_lengths = true;
        bool validate_occurs = true;
        bool validate_unknown_records = false;
        bool validate_unknown_fields = false;
    };
    class TransactionValidator {
      public:
        explicit TransactionValidator(const Options& opt = {}) : m_Opt(opt) {}

        std::vector<Diagnostic> Validate(const ebts::TransactionRule& tx,
                                         const DocumentView& doc) const;

      private:
        Options m_Opt;
        void ValidateRecordSets(const ebts::TransactionRule& tx,
                                const DocumentView& doc,
                                std::vector<Diagnostic>& out) const;
        void ValidateRecord(const ebts::RecordRule& rr, const DocumentView& doc,
                            std::vector<Diagnostic>& out) const;
        void ValidateField(const ebts::FieldRule& fr, const DocumentView& doc,
                           std::vector<Diagnostic>& out) const;
        void ValidateFieldInstance(const ebts::FieldRule& fr,
                                   const FieldInstanceView& view,
                                   std::vector<Diagnostic>& out) const;
        void ValidateSubfield(const ebts::SubfieldRule& sfr,
                              const nnist::Field& field,
                              std::vector<Diagnostic>& out) const;
        void ValidateItem(const ebts::ItemRule& rule, const nnist::Item& view,
                          std::vector<Diagnostic>& out) const;
        bool ValidateItemType(const ebts::ItemRule& rule,
                              const nnist::Item& view,
                              std::vector<Diagnostic>& out) const;
        void ValidateItemConstraints(const ebts::ItemRule& rule,
                                     const nnist::Item& view,
                                     std::vector<Diagnostic>& out) const;
        // void ValidateUnknownStructure() const;
        void UnknownRecord(const ebts::TransactionRule& tx,
                           const uint16_t record_type,
                           std::vector<Diagnostic>& out) const;
        void UnknownField(const ebts::TransactionRule& tx,
                          const uint16_t record_type, const uint16_t field,
                          std::vector<Diagnostic>& out) const;

        static SEVERITY PolicyToSeverity(ebts::UNKNOWN_FIELD_POLICY p);
        static Diagnostic MakeRecordSetDiag(SEVERITY sev, RULE_VIOLATION code,
                                            uint32_t total, uint32_t min,
                                            uint32_t max);
        static Diagnostic MakeRecordDiag(SEVERITY sev, RULE_VIOLATION code,
                                         uint16_t rt, uint32_t observed,
                                         uint32_t min, uint32_t max,
                                         std::string msg);
        static Diagnostic MakeFieldDiag(SEVERITY sev, RULE_VIOLATION code,
                                        const ebts::FieldRule& fr,
                                        uint32_t observed, uint32_t min,
                                        uint32_t max, std::string msg);
        static Diagnostic MakeSubfieldDiag(SEVERITY sev, RULE_VIOLATION code,
                                           const ebts::SubfieldRule& sfr,
                                           uint32_t observed, uint32_t min,
                                           uint32_t max, std::string msg);
        static Diagnostic MakeItemDiag(SEVERITY sev, RULE_VIOLATION code,
                                       const ebts::ItemRule& ir,
                                       uint32_t observed, uint32_t min,
                                       uint32_t max, std::string msg);
    };
}  // namespace OpenEFT::validator
