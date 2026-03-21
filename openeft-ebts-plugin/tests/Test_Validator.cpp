#include "Helpers.h"

TEST(Validator_MissingMandatoryField) {
    // Build rules where 2.001 is mandatory
    nxsd::SchemaRegistry reg;
    // Types
    const auto NS = std::string("test");
    auto tString10 = Q(NS, "String10");
    AddSimpleType(
        reg, tString10, nxsd::PrimitiveKind::String,
        nxsd::ValueFacet{/*min=*/{}, /*max=*/{}, /*minLen=*/1, /*maxLen=*/10});
    // EBTS annotations map schema element local name -> EBTS id + record type

    // Record type "R2" type containing two elements
    auto rec2Type = Q(NS, "Record2Type");
    nxsd::ElementNode eA{};
    eA.name = Q(NS, "FieldA");  // element local name is "FieldA"
    eA.type = tString10;
    eA.min_occurs = 1;
    eA.max_occurs = 1;
    AddComplexType(reg, rec2Type, {eA});

    EbtsAnnotStore ann;
    ann.Set(SchemaNodeRef{SCHEMA_NODE_KIND::ELEMENT, eA.name},
            EbtsFieldAnnotation{.ebts_id = "2.001", .record_type = 2});

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.001"}].seen_count = 1;

    // Build
    BuilderConfig cfg{};
    cfg.confidence_min_templates = 3;
    cfg.allow_soft_mandatory_upgrade = true;
    cfg.allow_forbidden_from_templates = false;

    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", /*tx_id=*/123, /*domain_id=*/1);

    nnist::File file;
    nnist::Record r{};
    r.type = 2;

    // No 2.001 field added
    file.records.push_back(r);

    AN2DocumentView view(file);

    TransactionValidator v;
    auto diags = v.Validate(compiled.tx, view);

    ASSERT_EQ(compiled.tx.record_count, 1u);
    ASSERT_EQ(compiled.tx.records[0].field_count, 1u);

    ASSERT_FALSE(diags.empty());
    ASSERT_EQ(diags[0].code, RULE_VIOLATION::MISSING_MANDATORY_FIELD);
    ASSERT_EQ(diags[0].record_type, 2);
    ASSERT_EQ(diags[0].field_id, 1);
}

TEST(Validator_FieldLengthTooShort) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    // simple type length = 3..3
    auto tStr3 = Q(NS, "Str3");
    AddSimpleType(reg, tStr3, nxsd::PrimitiveKind::String,
                  nxsd::ValueFacet{std::nullopt, std::nullopt, 3, 3});

    auto rec2Type = Q(NS, "Record2Type");

    nxsd::ElementNode eA{};
    eA.name = Q(NS, "FieldA");
    eA.type = tStr3;
    eA.min_occurs = 1;
    eA.max_occurs = 1;

    AddComplexType(reg, rec2Type, {eA});

    EbtsAnnotStore ann;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, eA.name},
            EbtsFieldAnnotation{.ebts_id = "2.001", .record_type = 2});

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.001"}].seen_count = 1;

    BuilderConfig cfg{};
    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", 123, 1);

    // Build document
    nnist::File file;
    nnist::Record r{};
    r.type = 2;

    nnist::Field f{};
    f.tag = {'2', '.', '0', '0', '1'};
    f.raw_field = {'A', 'B'};  // length = 2 (too short)
    r.fields.push_back(f);

    file.records.push_back(r);

    AN2DocumentView view(file);

    TransactionValidator v;
    auto diags = v.Validate(compiled.tx, view);

    ASSERT_FALSE(diags.empty());
    ASSERT_EQ(diags[0].code, RULE_VIOLATION::FIELD_LENGTH_TOO_SHORT);
}

TEST(Validator_FieldLengthTooLong) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    // simple type length = 3..3
    auto tStr3 = Q(NS, "Str3");
    AddSimpleType(reg, tStr3, nxsd::PrimitiveKind::String,
                  nxsd::ValueFacet{std::nullopt, std::nullopt, 3, 3});

    auto rec2Type = Q(NS, "Record2Type");

    nxsd::ElementNode eA{};
    eA.name = Q(NS, "FieldA");
    eA.type = tStr3;
    eA.min_occurs = 1;
    eA.max_occurs = 1;

    AddComplexType(reg, rec2Type, {eA});

    EbtsAnnotStore ann;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, eA.name},
            EbtsFieldAnnotation{.ebts_id = "2.001", .record_type = 2});

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.001"}].seen_count = 1;

    BuilderConfig cfg{};
    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", 123, 1);

    // Build document
    nnist::File file;
    nnist::Record r{};
    r.type = 2;

    nnist::Field f{};
    f.tag = {'2', '.', '0', '0', '1'};
    f.raw_field = {'A', 'B', 'C', 'D', 'E', 'F', 'G'};  // length = 7 (too long)
    r.fields.push_back(f);

    file.records.push_back(r);

    AN2DocumentView view(file);

    TransactionValidator v;
    auto diags = v.Validate(compiled.tx, view);

    ASSERT_FALSE(diags.empty());
    ASSERT_EQ(diags[0].code, RULE_VIOLATION::FIELD_LENGTH_TOO_LONG);
}

TEST(Validator_ForbiddenFieldPresent) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    auto tStr = Q(NS, "Str");
    AddSimpleType(reg, tStr, nxsd::PrimitiveKind::String);

    auto rec2Type = Q(NS, "Record2Type");
    nxsd::ElementNode e{};
    e.name = Q(NS, "FieldD");
    e.type = tStr;
    e.min_occurs = 0;
    e.max_occurs = 1;
    AddComplexType(reg, rec2Type, {e});

    EbtsAnnotStore ann;
    EbtsFieldAnnotation d{};
    d.ebts_id = "2.004";
    d.record_type = 2;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, e.name}, d);

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.004"}].seen_count = 0;

    BuilderConfig cfg{};
    cfg.confidence_min_templates = 3;
    cfg.allow_forbidden_from_templates = true;

    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", 123, 1);

    ASSERT_EQ(compiled.tx.record_count, 1);
    ASSERT_EQ(compiled.tx.records[0].field_count, 1u);

    const auto& fr = compiled.tx.records[0].fields[0];
    ASSERT_EQ(fr.presence, ebts::RULE_PRESENCE::FORBIDDEN);

    // Document contains forbidden field
    nnist::File file;
    nnist::Record r{};
    r.type = 2;

    nnist::Field f{};
    f.tag = {'2', '.', '0', '0', '4'};
    f.raw_field = {'X'};
    r.fields.push_back(f);
    
    file.records.push_back(r);

    AN2DocumentView view(file);

    TransactionValidator v;
    auto diags = v.Validate(compiled.tx, view);

    ASSERT_FALSE(diags.empty());
    ASSERT_EQ(diags[0].code, RULE_VIOLATION::FORBIDDEN_FIELD_PRESENT);
}

TEST(Validator_FieldOccursTooManyTimes) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    // simple type length = 3..3
    auto tStr3 = Q(NS, "Str3");
    AddSimpleType(reg, tStr3, nxsd::PrimitiveKind::String,
                  nxsd::ValueFacet{std::nullopt, std::nullopt, 3, 3});

    auto rec2Type = Q(NS, "Record2Type");

    nxsd::ElementNode eA{};
    eA.name = Q(NS, "FieldA");
    eA.type = tStr3;
    eA.min_occurs = 1;
    eA.max_occurs = 1;

    AddComplexType(reg, rec2Type, {eA});

    EbtsAnnotStore ann;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, eA.name},
            EbtsFieldAnnotation{.ebts_id = "2.001", .record_type = 2});

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.001"}].seen_count = 1;

    BuilderConfig cfg{};
    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", 123, 1);

    // Build document
    nnist::File file;
    nnist::Record r{};
    r.type = 2;

    nnist::Field f{};
    f.tag = {'2', '.', '0', '0', '1'};
    f.raw_field = {'A', 'B', 'C'};
    r.fields.push_back(f);
    r.fields.push_back(f);  // Too many fields!

    file.records.push_back(r);

    AN2DocumentView view(file);

    TransactionValidator v;
    auto diags = v.Validate(compiled.tx, view);

    ASSERT_FALSE(diags.empty());
    ASSERT_EQ(diags[0].code, RULE_VIOLATION::FIELD_OCCURS_OUT_OF_RANGE);
}