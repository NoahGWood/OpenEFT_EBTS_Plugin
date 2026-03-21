#pragma once
#include <cstdint>
#include <string_view>
#include <set>
/*
    EBTS / ANSI-NIST Rule Model
    ---------------------------
    This header defines a declarative, POD-only rule schema capable of
    expressing all structural, conditional, and semantic constraints
    found in ANSI/NIST-ITL and EBTS 11.x specifications.

    Design goals:
    - No ownership, no allocation
    - Immutable rule data
    - Serializable / codegen-friendly
    - Separation of predicates (conditions) from enforcement (rules)
*/

namespace ebts {

    /* ============================================================
        Core Enumerations
       ============================================================ */

    // Presence semantics for fields, subfields, items, records
    enum class RULE_PRESENCE : uint8_t {
        UNKNOWN=0,
        OPTIONAL,     // May appear
        MANDATORY,    // Must appear
        CONDITIONAL,  // Must appear if condition evaluates true
        FORBIDDEN     // Must not appear (often legacy suppression)
    };

    // Atomic value representation
    enum class VALUE_TYPE : uint8_t {
        BOOL,
        INTEGER,
        UNSIGNED,
        FLOAT,
        STRING,
        HEX_BINARY,
        B64_BINARY,
        BINARY,
        DATE,
        TIME,
        DATE_TIME,
        ENUM,
        COMPOSITE
    };

    // Character encoding rules
    enum class CHAR_ENCODING : uint8_t {
        ASCII7,
        UTF8,
        BINARY
    };

    // Generic comparison operators
    enum class COMPARISON_OP : uint8_t {
        EQUAL,
        NOT_EQUAL,
        LESS,
        LESS_EQUAL,
        GREATER,
        GREATER_EQUAL,
        IN_SET,
        NOT_IN_SET,
        MATCH_REGEX
    };

    // Operators used when evaluating a condition
    enum class DEPENDENCY_OP : uint8_t {
        EXISTS,
        NOT_EXISTS,
        EQUALS,
        NOT_EQUALS,
        IN_SET
    };

    // Rules governing groups of fields
    enum class EXCLUSIVITY_TYPE : uint8_t {
        MUTUALLY_EXCLUSIVE,    // No more than one may exist
        ONE_REQUIRED,          // At least one must exist
        EXACTLY_ONE_REQUIRED,  // Exactly one must exist
        AT_LEAST_ONE_REQUIRED  // One or more must exist
    };

    // Ordering constraints (traditional encoding)
    enum class ORDERING_RULE : uint8_t {
        MUST_BE_FIRST,
        MUST_BE_LAST,
        FIXED_ORDER
    };

    // Allowed character classes for string fields
    enum class CHARACTER_CLASS : uint8_t {
        NUMERIC,
        ALPHA,
        ALPHANUMERIC,
        UPPERCASE,
        HEX,
        PRINTABLE_ASCII
    };

    // Policy for unknown or unsupported fields
    enum class UNKNOWN_FIELD_POLICY : uint8_t {
        IGNORE,
        WARN,
        ERROR
    };

    // High-level semantic rule categories
    enum class SEMANTIC_RULE_TYPE : uint8_t {
        FIELD_EQUALS_COMPUTED_VALUE,
        FIELD_MATCHES_COUNT,
        FIELD_MATCHES_RECORD_COUNT,
        CUSTOM_VALIDATOR_HOOK
    };

    /* ============================================================
        Primitive Rule Components
       ============================================================ */

    // Numeric or enumerated value constraint
    struct ValueConstraint {
        COMPARISON_OP op;
        int64_t numeric_value;
        std::set<std::string> allowed_values;
        std::string pattern;

        inline bool Contains(const std::string& value) const {
            return allowed_values.find(value) != allowed_values.end();
        }
    };

    // Identifies a specific field within a record
    struct FieldRef {
        uint16_t record_type;  // e.g. 10
        uint16_t field_id;     // e.g. 003
    };

    /* ============================================================
        Conditions (pure predicates, no enforcement)
       ============================================================ */

    // Single boolean test against a field
    struct FieldCondition {
        FieldRef field;
        DEPENDENCY_OP op;
        int64_t value;  // used for EQUALS / IN_SET
    };

    // Logical grouping of conditions
    enum class CONDITION_LOGIC : uint8_t {
        AND,
        OR
    };

    struct FieldConditionGroup {
        const FieldCondition* conditions;
        uint32_t count;
        CONDITION_LOGIC logic;
    };

    /* ============================================================
        Enforcement Rules
       ============================================================ */

    // If <condition> then <action>
    struct FieldDependencyRule {
        FieldCondition if_condition;

        DEPENDENCY_OP then_op;  // EXISTS, NOT_EXISTS, EQUALS, etc.
        FieldRef then_field;
        int64_t then_value;  // used if then_op requires value
    };

    // Mutually exclusive or required field groups
    struct FieldGroupMember {
        uint16_t record_type;
        uint16_t field_id;
    };

    struct FieldGroupRule {
        EXCLUSIVITY_TYPE type;
        const FieldGroupMember* members;
        uint32_t count;
    };

    // Cross-record referential integrity
    struct LinkRule {
        FieldRef source;
        FieldRef target;
        bool must_exist;
    };

    // Conditional enforcement of a value constraint
    struct ConditionalConstraint {
        FieldCondition trigger;
        FieldRef target;
        ValueConstraint enforced;
    };

    // Record composition rules at transaction level
    struct RecordSetRule {
        const uint16_t* record_types;
        uint32_t count;

        uint32_t min_total;
        uint32_t max_total;
    };

    /* ============================================================
        Structural Rules (bottom-up)
       ============================================================ */

    // Smallest atomic value
    struct ItemRule {
        VALUE_TYPE type;
        RULE_PRESENCE presence;

        uint32_t min_length;  // for string/binary
        uint32_t max_length;

        const ValueConstraint* constraints;
        uint32_t constraint_count;
    };

    // Repeatable composite element inside a field
    struct SubfieldRule {
        uint16_t subfield_id;  // local identifier
        RULE_PRESENCE presence;

        uint32_t min_occurs;
        uint32_t max_occurs;

        const ItemRule* items;
        uint32_t item_count;
    };

    // ANSI/NIST / EBTS field definition
    struct FieldRule {
        uint16_t record_type;
        uint16_t field_id;

        RULE_PRESENCE presence;

        // Optional condition controlling CONDITIONAL / FORBIDDEN
        const FieldConditionGroup* presence_condition;
        uint32_t presence_condition_count;

        VALUE_TYPE type;
        CHAR_ENCODING encoding;

        uint32_t min_length=0;
        uint32_t max_length=0;

        uint32_t min_occurs=0;
        uint32_t max_occurs=0;

        const SubfieldRule* subfields;
        uint32_t subfield_count;

        const ValueConstraint* constraints;
        uint32_t constraint_count;
    };

    // Record-level structure and dependencies
    struct RecordRule {
        uint16_t record_type;

        uint32_t min_occurs;
        uint32_t max_occurs;

        // Optional condition gating applicability of this record
        const FieldConditionGroup* applies_when;

        const FieldRule* fields;
        uint32_t field_count;

        const FieldDependencyRule* dependencies;
        uint32_t dependency_count;
    };

    /* ============================================================
        Semantic & Transaction-Level Rules
       ============================================================ */

    struct SemanticRule {
        SEMANTIC_RULE_TYPE type;
        FieldRef target;
        uint32_t parameter;  // meaning defined by rule type
    };

    struct TransactionRule {
        std::string name;
        uint16_t transaction_type;  // e.g. CAR, FAUF mapped to ID
        uint16_t domain_id;         // EBTS DOM / profile

        UNKNOWN_FIELD_POLICY unknown_field_policy;

        const RecordRule* records;
        uint32_t record_count;

        const RecordSetRule* record_sets;
        uint32_t record_set_count;

        const FieldGroupRule* field_groups;
        uint32_t field_group_count;

        const LinkRule* link_rules;
        uint32_t link_rule_count;

        const ConditionalConstraint* conditional_constraints;
        uint32_t conditional_constraint_count;

        const SemanticRule* semantic_rules;
        uint32_t semantic_rule_count;
    };

}  // namespace ebts