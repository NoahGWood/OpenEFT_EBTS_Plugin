#include "Helpers.h"

TEST(Serialize_Rules) {
    OpenEFT::Profile p;
    std::filesystem::path testDir = TEST_DATA_DIR;
    std::filesystem::path mpdPath =
        testDir / "EBTS 11.2 XML IEPD_20250212/mpd-catalog.xml";
    p.LoadFromCatalog(mpdPath);
    p.Compile();

    auto* rules = p.GetRules("FAUF");
    // OpenEFT::rules::SaveRules("FAUF", *rules);
    // In Test_SerDes.cpp
    OpenEFT::rules::SaveRules("./", { {"FAUF", *rules} });
}