#include "Helpers.h"

using namespace OpenEFT;

TEST(PresenceDB_BasicAggregation) {
    PresenceDB db;

    db.IncrementTemplate("FAUF");
    db.Record("FAUF", 10, "1.001");
    db.Record("FAUF", 10, "2.005");

    db.IncrementTemplate("FAUF");
    db.Record("FAUF", 10, "1.001");

    ASSERT_EQ(db.TemplateCount("FAUF"), 2);
    ASSERT_EQ(db.SeenCount("FAUF", 10, "1.001"), 2);
    ASSERT_EQ(db.SeenCount("FAUF", 10, "2.005"), 1);
}