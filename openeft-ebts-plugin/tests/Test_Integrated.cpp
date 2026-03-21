#include "Helpers.h"

TEST(Profile_ExtractTxCode) {
    std::filesystem::path p(
        "Template(FAUF)FederalApplicantUserFeeTransaction.xml");
    REQUIRE_EQ(OpenEFT::ExtractTxCodeFromFilename(p), "FAUF");
}

TEST(Profile_FullCompile_MinimalFixture) {
    OpenEFT::Profile p;

    std::filesystem::path testDir = TEST_DATA_DIR;
    std::filesystem::path mpdPath = testDir / "profile/minimal_mpd.xml";
    p.LoadFromCatalog(mpdPath);
    p.Compile();

    const auto* rules = p.GetRules("FAUF");
    ASSERT_NE(rules, nullptr);
    REQUIRE_EQ(p.GetPresenceDB().TemplateCount("FAUF"), 2);
}

TEST(Validator_Legacy_CAR_Minimal) {
    std::filesystem::path testDir = TEST_DATA_DIR;
    std::filesystem::path mpdPath =
        testDir / "EBTS 11.2 XML IEPD_20250212/mpd-catalog.xml";

    OpenEFT::Profile p;
    p.LoadFromCatalog(mpdPath);

    std::filesystem::path an2Path = testDir / "AN2/valid1.16.an2";

    auto* rules = p.GetRules("CAR");
    ASSERT_NE(rules, nullptr);
    ASSERT_NE(rules->tx.records, nullptr);
    auto data = nnist::READ_FILE(an2Path);
    nnist::File file = nnist::PARSE_FILE(data);
    AN2DocumentView view(file);
    Options opt;
    opt.validate_unknown_fields = false;
    TransactionValidator validator(opt);
    auto diags = validator.Validate(rules->tx, view);
    // for (uint32_t i = 0; i < rules->tx.record_count; ++i) {
    //     const auto& rr = rules->tx.records[i];
    //     std::cout << "RT: " << rr.record_type << " fields: " <<
    //     rr.field_count
    //               << "\n";
    // }
    // for (const auto& diag : diags) {
    //     std::cout << diag.message << "\t";
    //     std::cout << "Record: " << diag.record_type
    //               << ", Field: " << diag.field_id << ", "
    //               << "Min: " << diag.expected_min
    //               << ", Max: " << diag.expected_max
    //               << ", Observed: " << diag.observed << "\n";
    // }
    // We expect this to fail validation
    ASSERT_FALSE(diags.empty());
    ASSERT_EQ(diags.size(), 7);
    // expected missing field 1.013
    ASSERT_EQ(diags[0].record_type, 1);
    ASSERT_EQ(diags[0].field_id, 13);
    ASSERT_EQ(diags[0].severity, OpenEFT::validator::SEVERITY::ERROR);
    // expected missing field 2.014
    ASSERT_EQ(diags[1].record_type, 2);
    ASSERT_EQ(diags[1].field_id, 14);
    ASSERT_EQ(diags[1].severity, OpenEFT::validator::SEVERITY::ERROR);
    // expected missing field 2.047
    ASSERT_EQ(diags[2].record_type, 2);
    ASSERT_EQ(diags[2].field_id, 47);
    ASSERT_EQ(diags[2].severity, OpenEFT::validator::SEVERITY::ERROR);
    // expected missing field 10.903
    ASSERT_EQ(diags[3].record_type, 10);
    ASSERT_EQ(diags[3].field_id, 903);
    ASSERT_EQ(diags[3].severity, OpenEFT::validator::SEVERITY::ERROR);
    // expected missing field 14.200
    ASSERT_EQ(diags[4].record_type, 14);
    ASSERT_EQ(diags[4].field_id, 200);
    ASSERT_EQ(diags[4].severity, OpenEFT::validator::SEVERITY::ERROR);
    // expected invalid len 17.014
    ASSERT_EQ(diags[5].record_type, 17);
    ASSERT_EQ(diags[5].field_id, 14);
    ASSERT_EQ(diags[5].severity, OpenEFT::validator::SEVERITY::ERROR);
    ASSERT_EQ(diags[5].message, "Field length below minLength");
    ASSERT_EQ(diags[5].expected_min, 4);
    ASSERT_EQ(diags[5].expected_max, 4);
    ASSERT_EQ(diags[6].record_type, 17);
    ASSERT_EQ(diags[6].field_id, 15);
    ASSERT_EQ(diags[6].severity, OpenEFT::validator::SEVERITY::ERROR);
    ASSERT_EQ(diags[6].message, "Field length below minLength");
    ASSERT_EQ(diags[6].expected_min, 4);
    ASSERT_EQ(diags[6].expected_max, 4);
}

TEST(Profile_BuildAnnotations_SingleFile) {
    std::filesystem::path testDir = TEST_DATA_DIR;
    std::filesystem::path mpdPath =
        testDir / "profile/minimal_mpd.xml";

    OpenEFT::Profile p;
    p.LoadFromCatalog(mpdPath);

    nxsd::SchemaNodeRef ref{nxsd::SCHEMA_NODE_KIND::ELEMENT, {"","PersonName"}};
    const EbtsAnnotStore& annot = p.GetAnnotations();

    // annot.ForEach([&](const auto& ref, const auto& value) {
    //     std::cout << ref.name.ns << '.' << ref.name.local << "\n";
    //     std::cout << value.ebts_id <<"\n";
    //     std::cout << value.record_type << "\n";
    // });

    auto* ann = annot.Get(ref);
    ASSERT_NE(ann, nullptr);
    ASSERT_EQ(ann->ebts_id, "1.001");
    ASSERT_EQ(ann->record_type, 1);
}

TEST(Profile_PresenceAggregation) {
    std::filesystem::path testDir = TEST_DATA_DIR;
    std::filesystem::path mpdPath =
        testDir / "profile/minimal_mpd.xml";

    OpenEFT::Profile p;
    p.LoadFromCatalog(mpdPath);

    

    ASSERT_EQ(p.GetPresenceDB().TemplateCount("FAUF"), 2);

    auto freq = p.GetPresenceDB().SeenCount("FAUF", 1, "1.001");
    ASSERT_EQ(freq, 2);

    auto freq2 = p.GetPresenceDB().SeenCount("FAUF", 2, "2.005");
    ASSERT_EQ(freq2, 1);
}