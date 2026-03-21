#include <IEPForge/IEPForge.h>
#include <NTest.h>
#include <nxsd/nxsd.h>
#include <openeft_ebts_plugin/openeft_ebts_plugin.h>
#include <openeft_ebts_plugin/rules/helpers.h>
#include <tinyxml2.h>

#include <filesystem>
#include <iostream>
#include <optional>
#include <regex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace nxsd;
using namespace OpenEFT::rules;

/* ============================================================
 * PASS 1: Build annotations from XML comments
 * ============================================================ */

static void BuildAnnotationsFromTemplate(iep::Walker& walker,
                                         const std::filesystem::path& xml,
                                         EbtsAnnotStore& ebts) {
    walker.WalkFile(xml,
                    [&](const iep::WalkContext&, const iep::ElementVisit& ev) {
                        std::optional<ParsedEbtsComment> parsed;
                        for (const auto& line : ev.comments.lines) {
                            parsed = ParseEbtsCommentLine(line);
                            if (parsed)
                                break;
                        }
                        if (!parsed)
                            return;

                        SchemaNodeRef ref{SCHEMA_NODE_KIND::ELEMENT, ev.name};

                        if (ebts.Get(ref))
                            return;  // already annotated

                        EbtsFieldAnnotation ann;
                        ann.ebts_id = parsed->ebts_id;
                        ann.record_type = parsed->record_type;

                        ebts.Set(ref, std::move(ann));
                    });
}

static void IterateTemplates_BuildAnnotations(iep::Walker& walker,
                                              const std::filesystem::path& path,
                                              EbtsAnnotStore& ebts) {
    if (std::filesystem::is_directory(path)) {
        for (const auto& e : std::filesystem::directory_iterator(path)) {
            if (e.is_regular_file() && e.path().extension() == ".xml") {
                BuildAnnotationsFromTemplate(walker, e.path(), ebts);
            }
        }
    } else {
        BuildAnnotationsFromTemplate(walker, path, ebts);
    }
}

/* ============================================================
 * PASS 2: Presence DB
 * ============================================================ */

static void LoadTemplatePresence(iep::Walker& walker,
                                 const std::filesystem::path& xml,
                                 const std::string& tx_code,
                                 PresenceDB& presence, EbtsAnnotStore& ebts) {
    presence.IncrementTemplate(tx_code);

    std::unordered_set<PresenceKey, PresenceKeyHash> seen;

    walker.WalkFile(xml,
                    [&](const iep::WalkContext&, const iep::ElementVisit& ev) {
                        SchemaNodeRef ref{SCHEMA_NODE_KIND::ELEMENT, ev.name};

                        if (auto* ann = ebts.Get(ref)) {
                            seen.insert({ann->record_type, ann->ebts_id});
                        }
                    });

    for (const auto& k : seen) {
        presence.Record(tx_code, k.record_type, k.ebts_id);
    }
}

static void IterateTemplates_Presence(iep::Walker& walker,
                                      const std::filesystem::path& path,
                                      PresenceDB& presence,
                                      EbtsAnnotStore& ebts) {
    if (std::filesystem::is_directory(path)) {
        for (const auto& e : std::filesystem::directory_iterator(path)) {
            if (e.is_regular_file() && e.path().extension() == ".xml") {
                std::string tx = OpenEFT::ExtractTxCodeFromFilename(e.path());
                LoadTemplatePresence(walker, e.path(), tx, presence, ebts);
            }
        }
    } else {
        std::string tx = OpenEFT::ExtractTxCodeFromFilename(path);
        LoadTemplatePresence(walker, path, tx, presence, ebts);
    }
}

static bool HasConfidence(uint32_t total_templates) {
    return total_templates >= 3;  // tweak to taste
}

static const char* PresenceLabel(uint32_t seen, uint32_t total) {
    if (total == 0)
        return "NONE";
    if (!HasConfidence(total))
        return "OBSERVED";  // don't overclaim
    if (seen == 0)
        return "FORBIDDEN";
    if (seen == total)
        return "MANDATORY";
    return "OPTIONAL";
}

using TxSet = std::unordered_set<std::string>;

struct PresenceKeyEq {
    bool operator()(const PresenceKey& a, const PresenceKey& b) const {
        return a == b;
    }
};

static std::unordered_map<PresenceKey, TxSet, PresenceKeyHash, PresenceKeyEq>
BuildFieldUsage(const PresenceDB& presence) {
    std::unordered_map<PresenceKey, TxSet, PresenceKeyHash, PresenceKeyEq>
        usage;

    for (const auto& [tx, fields] : presence.by_transaction) {
        for (const auto& [key, stats] : fields) {
            if (stats.seen_count > 0)
                usage[key].insert(tx);
        }
    }
    return usage;
}

static void DumpFieldUsage(
    const std::unordered_map<PresenceKey, TxSet, PresenceKeyHash,
                             PresenceKeyEq>& usage) {
    std::cout << "\n=== FIELD USAGE (CROSS-TX) ===\n";
    for (const auto& [key, txs] : usage) {
        std::cout << "REC " << key.record_type << " EBTS " << key.ebts_id
                  << " appears in " << txs.size() << " tx: ";
        bool first = true;
        for (const auto& t : txs) {
            if (!first)
                std::cout << ", ";
            std::cout << t;
            first = false;
        }
        std::cout << "\n";
    }
    std::cout << "==============================\n";
}

static void DumpConditionalCandidates(
    const PresenceDB& presence,
    const std::unordered_map<PresenceKey, TxSet, PresenceKeyHash,
                             PresenceKeyEq>& usage) {
    // Collect all known tx codes
    std::unordered_set<std::string> allTx;
    for (const auto& [tx, _] : presence.by_transaction)
        allTx.insert(tx);

    std::cout << "\n=== CONDITIONAL PRESENCE CANDIDATES ===\n";
    for (const auto& [key, txs] : usage) {
        if (txs.empty())
            continue;
        if (txs.size() == allTx.size())
            continue;  // global field, not conditional

        std::cout << "IF TOT in {";
        bool first = true;
        for (const auto& t : txs) {
            if (!first)
                std::cout << ", ";
            std::cout << t;
            first = false;
        }
        std::cout << "} THEN field REC " << key.record_type << " EBTS "
                  << key.ebts_id << " is PRESENT (else likely forbidden)\n";
    }
    std::cout << "======================================\n";
}

static void DumpRecordSets(const PresenceDB& presence) {
    std::cout << "\n=== RECORD SETS (BY TX) ===\n";

    for (const auto& [tx, fields] : presence.by_transaction) {
        std::unordered_set<int> recs;
        for (const auto& [key, stats] : fields) {
            if (stats.seen_count > 0)
                recs.insert(key.record_type);
        }

        std::cout << "TX " << tx << " uses record types: ";
        bool first = true;
        for (int rt : recs) {
            if (!first)
                std::cout << ", ";
            std::cout << rt;
            first = false;
        }
        std::cout << "\n";
    }

    std::cout << "===========================\n";
}

static void CompareAgainstSchemaMinOccurs(const SchemaRegistry& reg,
                                          const PresenceDB& presence,
                                          const EbtsAnnotStore& ebts) {
    std::cout << "\n=== SCHEMA minOccurs vs OBSERVED ===\n";

    // Build a quick tx lookup for field presence (seen>0)
    for (const auto& [tx, fields] : presence.by_transaction) {
        std::cout << "TX " << tx << "\n";

        // For every schema element that is EBTS-annotated, compare:
        for (const auto& [typeName, typeNode] : reg.types) {
            for (const auto& el : typeNode.elements) {
                SchemaNodeRef ref{SCHEMA_NODE_KIND::ELEMENT, el.name};
                const auto* ann = ebts.Get(ref);
                if (!ann)
                    continue;

                PresenceKey key{ann->record_type, ann->ebts_id};

                uint32_t seen = 0;
                auto itFieldMap = fields.find(key);
                if (itFieldMap != fields.end())
                    seen = itFieldMap->second.seen_count;
                uint32_t total = presence.template_counts.at(tx);

                const char* inferred = PresenceLabel(seen, total);
                bool schema_required = (el.min_occurs > 0);

                // Only print interesting mismatches
                if (schema_required && std::string(inferred) == "FORBIDDEN") {
                    std::cout << "  MISMATCH: XSD requires " << ann->ebts_id
                              << " but observed FORBIDDEN\n";
                }
                if (!schema_required && std::string(inferred) == "MANDATORY") {
                    std::cout
                        << "  NOTE: XSD optional but observed mandatory-ish "
                        << ann->ebts_id << " (" << seen << "/" << total
                        << ")\n";
                }
            }
        }
        std::cout << "\n";
    }

    std::cout << "=====================================\n";
}

struct CompiledField {
    int record_type;
    std::string ebts_id;
    std::string presence;  // "OBSERVED"/"OPTIONAL"/"MANDATORY"/"FORBIDDEN"
};

struct CompiledTransactionRule {
    std::string tx;
    std::vector<int> record_types;
    std::vector<CompiledField> fields;
};

static CompiledTransactionRule CompileTxRuleFromPresence(
    const std::string& tx, const PresenceDB& presence) {
    CompiledTransactionRule out;
    out.tx = tx;

    auto it = presence.by_transaction.find(tx);
    if (it == presence.by_transaction.end())
        return out;

    uint32_t total = presence.template_counts.at(tx);

    std::unordered_set<int> recs;
    for (const auto& [key, stats] : it->second) {
        recs.insert(key.record_type);
        CompiledField f;
        f.record_type = key.record_type;
        f.ebts_id = key.ebts_id;
        f.presence = PresenceLabel(stats.seen_count, total);
        out.fields.push_back(std::move(f));
    }

    out.record_types.assign(recs.begin(), recs.end());
    std::sort(out.record_types.begin(), out.record_types.end());
    std::sort(out.fields.begin(), out.fields.end(),
              [](const CompiledField& a, const CompiledField& b) {
                  if (a.record_type != b.record_type)
                      return a.record_type < b.record_type;
                  return a.ebts_id < b.ebts_id;
              });

    return out;
}

static void DumpCompiledTxRule(const CompiledTransactionRule& r) {
    std::cout << "\n=== COMPILED TX RULE (PROTO) ===\n";
    std::cout << "TX: " << r.tx << "\nRecords: ";
    for (size_t i = 0; i < r.record_types.size(); ++i) {
        if (i)
            std::cout << ", ";
        std::cout << r.record_types[i];
    }
    std::cout << "\nFields:\n";
    for (const auto& f : r.fields) {
        std::cout << "  REC " << f.record_type << " EBTS " << f.ebts_id
                  << " presence=" << f.presence << "\n";
    }
    std::cout << "================================\n";
}

enum class FieldClass {
    GLOBAL_CORE,       // appears in all tx
    COMMON,            // appears in > 50%
    CONDITIONAL,       // appears in >1 but <50%
    TRANSACTION_SPEC   // appears in 1
};

/* ============================================================
 * TEST
 * ============================================================ */

TEST(SmokeTest_PresenceDB) {
    std::filesystem::path testDir = TEST_DATA_DIR;
    std::filesystem::path mpdPath =
        testDir / "EBTS 11.2 XML IEPD_20250212/mpd-catalog.xml";

    ASSERT_TRUE(std::filesystem::exists(mpdPath));

    // ------------------------------------------------------------
    // Discover schemas + templates from MPD
    // ------------------------------------------------------------
    std::vector<std::filesystem::path> schemas;
    std::vector<std::filesystem::path> templates;

    tinyxml2::XMLDocument doc;
    ASSERT_EQ(doc.LoadFile(mpdPath.string().c_str()), tinyxml2::XML_SUCCESS);

    auto* root = doc.RootElement();
    ASSERT_TRUE(root);

    std::function<void(tinyxml2::XMLElement*)> walk =
        [&](tinyxml2::XMLElement* n) {
            if (!n)
                return;

            std::string local = n->Name();
            auto pos = local.find(':');
            if (pos != std::string::npos)
                local = local.substr(pos + 1);

            if (local == "XMLSchemaDocument" ||
                local == "ExtensionSchemaDocument") {
                if (const char* path = n->Attribute("c:pathURI")) {
                    schemas.push_back(mpdPath.parent_path() / path);
                }
            }

            if (local == "IEPSampleXMLDocument") {
                if (const char* path = n->Attribute("c:pathURI")) {
                    std::string p = path;
                    if (p.ends_with("*"))
                        p.pop_back();
                    templates.push_back(mpdPath.parent_path() / p);
                }
            }

            for (auto* c = n->FirstChildElement(); c;
                 c = c->NextSiblingElement())
                walk(c);
        };

    for (auto* el = root->FirstChildElement(); el;
         el = el->NextSiblingElement())
        walk(el);

    // ------------------------------------------------------------
    // Load schemas
    // ------------------------------------------------------------
    SchemaLoader loader;
    SchemaRegistry reg;

    for (const auto& xsd : schemas) {
        ASSERT_TRUE(std::filesystem::exists(xsd));
        ASSERT_TRUE(loader.LoadFile(xsd, reg));
    }

    // ------------------------------------------------------------
    // Run passes
    // ------------------------------------------------------------
    iep::Walker walker(reg);
    EbtsAnnotStore ebts;
    PresenceDB presence;

    // PASS 1: annotations
    for (const auto& p : templates)
        IterateTemplates_BuildAnnotations(walker, p, ebts);

    // ASSERT_GT(ebts.Size(), 0u);

    // PASS 2: presence
    for (const auto& p : templates)
        IterateTemplates_Presence(walker, p, presence, ebts);

    // ------------------------------------------------------------
    // Dump inferred rules
    // ------------------------------------------------------------
    // std::cout << "\n=== PRESENCE MATRIX ===\n";

    // for (const auto& [tx, fields] : presence.by_transaction) {
    //     std::cout << "Transaction: " << tx << "\n";
    //     uint32_t total = presence.template_counts[tx];

    //     for (const auto& [key, stats] : fields) {
    //         std::string inferred =
    //             (stats.seen_count == total)
    //                 ? "MANDATORY"
    //                 : "OPTIONAL";

    //         std::cout << "  REC " << key.record_type
    //                   << "  EBTS " << key.ebts_id
    //                   << "  " << stats.seen_count
    //                   << "/" << total
    //                   << " => " << inferred
    //                   << "\n";
    //     }
    //     std::cout << "\n";
    // }
    // std::cout << "========================\n";

    // auto usage = BuildFieldUsage(presence);
    // DumpFieldUsage(usage);
    // DumpConditionalCandidates(presence, usage);
    // DumpRecordSets(presence);
    // CompareAgainstSchemaMinOccurs(reg, presence, ebts);

    // // Emit proto compiled rules per tx
    // for (const auto& [tx, _] : presence.by_transaction) {
    //     auto rule = CompileTxRuleFromPresence(tx, presence);
    //     DumpCompiledTxRule(rule);
    // }
}