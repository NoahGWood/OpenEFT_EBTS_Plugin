#include "Helpers.h"

TEST(RuleBuilder_EmitsFieldsWithPresenceOccursAndLength) {
    nxsd::SchemaRegistry reg;

    // Types
    const auto NS = std::string("test");
    auto tString10 = Q(NS, "String10");
    AddSimpleType(
        reg, tString10, nxsd::PrimitiveKind::String,
        nxsd::ValueFacet{/*min=*/{}, /*max=*/{}, /*minLen=*/1, /*maxLen=*/10});

    // Record type "R2" complex type containing two elements
    auto rec2Type = Q(NS, "Record2Type");
    nxsd::ElementNode eA{};
    eA.name = Q(NS, "FieldA");  // element local name is "FieldA"
    eA.type = tString10;
    eA.min_occurs = 1;
    eA.max_occurs = 1;

    nxsd::ElementNode eB{};
    eB.name = Q(NS, "FieldB");
    eB.type = tString10;
    eB.min_occurs = 0;
    eB.max_occurs = 3;

    AddComplexType(reg, rec2Type, {eA, eB});

    // EBTS annotations map schema element local name -> EBTS id + record type
    EbtsAnnotStore ann;
    ann.Set(SchemaNodeRef{SCHEMA_NODE_KIND::ELEMENT, eA.name},
            EbtsFieldAnnotation{.ebts_id = "2.001", .record_type = 2});

    ann.Set(SchemaNodeRef{SCHEMA_NODE_KIND::ELEMENT, eB.name},
            EbtsFieldAnnotation{.ebts_id = "2.002", .record_type = 2});

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.001"}].seen_count = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.002"}].seen_count = 1;

    auto it = reg.types.find(nxsd::QName{"test", "String10"});
    ASSERT_TRUE(it != reg.types.end());
    ASSERT_TRUE(it->second.facets.has_value());
    ASSERT_TRUE(it->second.facets->min_length.has_value());
    ASSERT_EQ(*it->second.facets->min_length, 1);

    // Build
    BuilderConfig cfg{};
    cfg.confidence_min_templates = 3;
    cfg.allow_soft_mandatory_upgrade = true;
    cfg.allow_forbidden_from_templates = false;

    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", /*tx_id=*/123, /*domain_id=*/1);

    ASSERT_EQ(compiled.tx.transaction_type, 123);
    ASSERT_EQ(compiled.tx.domain_id, 1);

    // One record rule for record type 2
    ASSERT_EQ(compiled.tx.record_count, 1u);
    ASSERT_EQ(compiled.tx.records[0].record_type, 2);

    auto& rr = compiled.tx.records[0];

    ASSERT_EQ(rr.field_count, 2u);

    // Field ids should be numeric: 001->1, 002->2
    ASSERT_EQ(rr.fields[0].field_id, 1);
    ASSERT_EQ(rr.fields[1].field_id, 2);

    // FieldA is mandatory due to XSD min_occurs=1
    ASSERT_EQ(rr.fields[0].presence, ebts::RULE_PRESENCE::MANDATORY);
    ASSERT_EQ(rr.fields[0].min_occurs, 1u);
    ASSERT_EQ(rr.fields[0].max_occurs, 1u);

    // FieldB is optional (XSD optional, not always present)
    ASSERT_EQ(rr.fields[1].presence, ebts::RULE_PRESENCE::OPTIONAL);
    ASSERT_EQ(rr.fields[1].min_occurs, 0u);
    ASSERT_EQ(rr.fields[1].max_occurs, 3u);

    // Length facets propagated
    ASSERT_EQ(rr.fields[0].min_length, 1u);
    ASSERT_EQ(rr.fields[0].max_length, 10u);

    // Value type mapping for string
    ASSERT_EQ(rr.fields[0].type, ebts::VALUE_TYPE::STRING);
}

TEST(RuleBuilder_SoftMandatoryUpgrade_WhenAlwaysSeen) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    auto tStr = Q(NS, "Str");
    AddSimpleType(reg, tStr, nxsd::PrimitiveKind::String,
                  nxsd::ValueFacet{{}, {}, 0, 50});

    auto rec2Type = Q(NS, "Record2Type");
    nxsd::ElementNode e{};
    e.name = Q(NS, "FieldC");
    e.type = tStr;
    e.min_occurs = 0;  // XSD optional
    e.max_occurs = 1;
    AddComplexType(reg, rec2Type, {e});

    EbtsAnnotStore ann;
    EbtsFieldAnnotation c{};
    c.ebts_id = "2.003";
    c.record_type = 2;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, e.name}, c);

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.003"}].seen_count = 3;

    BuilderConfig cfg{};
    cfg.confidence_min_templates = 3;
    cfg.allow_soft_mandatory_upgrade = true;

    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", 123, 1);

    ASSERT_EQ(compiled.tx.record_count, 1u);
    const auto& rr = compiled.tx.records[0];
    ASSERT_EQ(rr.field_count, 1u);

    // Upgraded to mandatory by evidence
    ASSERT_EQ(rr.fields[0].presence, ebts::RULE_PRESENCE::MANDATORY);
}

TEST(RuleBuilder_ForbidOptionalField_WhenNeverSeenAndConfigured) {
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

    auto& rr = compiled.tx.records[0];
    // FieldA is FORBIDDEN due to config
    ASSERT_EQ(rr.fields[0].presence, ebts::RULE_PRESENCE::FORBIDDEN);
    ASSERT_EQ(compiled.tx.record_count, 1u);
    ASSERT_EQ(compiled.tx.records[0].field_count, 1u);
    ASSERT_EQ(compiled.tx.records[0].fields[0].presence,
              ebts::RULE_PRESENCE::FORBIDDEN);
}

TEST(RuleBuilder_ResolvesRefElements_UsingGlobalElementsMap) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    auto tStr10 = Q(NS, "Str10");
    AddSimpleType(reg, tStr10, nxsd::PrimitiveKind::String,
                  nxsd::ValueFacet{{}, {}, 1, 10});

    // Global element: GlobalX -> Str10
    auto globalX = Q(NS, "GlobalX");
    reg.globalElements[globalX] = tStr10;

    // Record element references GlobalX
    auto rec2Type = Q(NS, "Record2Type");
    nxsd::ElementNode e{};
    e.name = globalX;       // ref name
    e.type = Q(NS, "???");  // often unused / placeholder in refs
    e.is_ref = true;
    e.min_occurs = 0;
    e.max_occurs = 1;

    AddComplexType(reg, rec2Type, {e});

    nxsd::ResolveElementRefs(reg);

    EbtsAnnotStore ann;
    EbtsFieldAnnotation a{};
    a.ebts_id = "2.010";
    a.record_type = 2;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, e.name}, a);

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.010"}].seen_count = 1;

    BuilderConfig cfg{};
    cfg.confidence_min_templates = 3;

    TransactionRuleBuilder b(reg, ann, presence, cfg);
    auto compiled = b.Build("FAUF", 123, 1);

    const auto& rr = compiled.tx.records[0];
    ASSERT_EQ(rr.field_count, 1u);

    // Ensure length facets came from Str10 (resolved via globalElements)
    ASSERT_EQ(rr.fields[0].min_length, 1u);
    ASSERT_EQ(rr.fields[0].max_length, 10u);
    ASSERT_EQ(rr.fields[0].type, ebts::VALUE_TYPE::STRING);
}

TEST(RuleBuilder_FieldsSortedByNumericFieldId) {
    nxsd::SchemaRegistry reg;
    const auto NS = std::string("test");

    auto tStr = Q(NS, "Str");
    AddSimpleType(reg, tStr, nxsd::PrimitiveKind::String);

    auto rec2Type = Q(NS, "Record2Type");
    nxsd::ElementNode e1{Q(NS, "E1"), tStr, 0, 1};
    nxsd::ElementNode e2{Q(NS, "E2"), tStr, 0, 1};
    AddComplexType(reg, rec2Type, {e1, e2});

    EbtsAnnotStore ann;
    EbtsFieldAnnotation a{};
    a.ebts_id = "2.100";
    a.record_type = 2;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, e1.name}, a);

    EbtsFieldAnnotation b{};
    b.ebts_id = "2.010";
    b.record_type = 2;
    ann.Set({nxsd::SCHEMA_NODE_KIND::ELEMENT, e2.name}, b);

    PresenceDB presence;
    presence.template_counts["FAUF"] = 3;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.100"}].seen_count = 1;
    presence.by_transaction["FAUF"][PresenceKey{2, "2.010"}].seen_count = 1;

    TransactionRuleBuilder builder(reg, ann, presence, {});
    auto compiled = builder.Build("FAUF", 123, 1);

    const auto& rr = compiled.tx.records[0];
    ASSERT_EQ(rr.field_count, 2u);

    // Numeric order: 10 then 100
    ASSERT_EQ(rr.fields[0].field_id, 10);
    ASSERT_EQ(rr.fields[1].field_id, 100);
}