// #include <IEPForge/IEPForge.h>
// #include <NTest.h>
// #include <nxsd/nxsd.h>
// #include <openeft-ebts-plugin/openeft-ebts-plugin.h>
// #include <tinyxml2.h>

// #include <filesystem>
// #include <vector>

// using namespace nxsd;

// struct PresenceFact {
//     QName element;
//     int record_type;
//     std::string transaction_code;
// };

// static void LoadTemplate(iep::Walker& walker, SchemaRegistry& schema,
//                          const std::filesystem::path& xml) {
//     walker.WalkFile(
//         xml, [&](const iep::WalkContext& ctx, const iep::ElementVisit& ev) {
//             // std::cout << "XML: " << xml << "\n";
//             ASSERT_NE(ctx.schema, nullptr);
//             // std::cout << "Comments: ";
//             for (const auto& line : ev.comments.lines) {
//                 // std::cout << line << ",";
//             }
//             // std::cout << "\n";
//         });
// }
// static void IterateTemplateDirectory(iep::Walker& walker,
//                                      SchemaRegistry& schema,
//                                      const std::filesystem::path& xml) {
//     // std::cout << "XML: " << xml << "\n";
//     if (std::filesystem::is_directory(xml)) {
//         for (const auto& entry : std::filesystem::directory_iterator(xml)) {
//             if (entry.is_regular_file()) {
//                 LoadTemplate(walker, schema, entry);
//             }
//         }
//     } else {
//         LoadTemplate(walker, schema, xml);
//     }
// }

// /**
//  * @brief
//  * 1. Load mpd-catalog.xml
//  * 2. Extract XMLSchemaDocuments and ExtensionSchemaDocuments
//  * 3. Load extracted docs into NXSD
//  * 3. Load samples from IEPSampleXMLDocument
//  * 4. Walk samples using IEPForge
//  * 5. Use annotation (comments) & registry to build rules
//  */
// TEST(SmokeTest) {
//     std::filesystem::path testDir = TEST_DATA_DIR;
//     std::filesystem::path mpdPath =
//         testDir / "EBTS 11.2 XML IEPD_20250212/mpd-catalog.xml";

//     ASSERT_TRUE(std::filesystem::exists(mpdPath));

//     // ---- Step 1: Discover schema paths & templates from MPD ---- //
//     std::vector<std::filesystem::path> schemas;
//     std::vector<std::filesystem::path> templates;
//     tinyxml2::XMLDocument doc;
//     ASSERT_EQ(doc.LoadFile(mpdPath.string().c_str()), tinyxml2::XML_SUCCESS);

//     auto* root = doc.RootElement();
//     ASSERT_TRUE(root);

//     for (auto* el = root->FirstChildElement(); el;
//          el = el->NextSiblingElement()) {
//         // Walk descendants looking for c:XMLSchemaDocument /
//         // c:ExtensionSchemaDocument
//         std::function<void(tinyxml2::XMLElement*)> walk =
//             [&](tinyxml2::XMLElement* n) {
//                 if (!n)
//                     return;

//                 std::string local = n->Name();
//                 auto pos = local.find(':');
//                 if (pos != std::string::npos)
//                     local = local.substr(pos + 1);

//                 if (local == "XMLSchemaDocument" ||
//                     local == "ExtensionSchemaDocument") {
//                     const char* path = n->Attribute("c:pathURI");
//                     if (path) {
//                         schemas.push_back(mpdPath.parent_path() / path);
//                     }
//                 }
//                 if (local == "IEPSampleXMLDocument") {
//                     const char* path = n->Attribute("c:pathURI");
//                     if (path) {
//                         std::string np = path;
//                         // handle wildcards
//                         if (std::string(path).ends_with("*")) {
//                             np.pop_back();  // Just force it as a directory
//                         }
//                         templates.push_back(mpdPath.parent_path() / np);
//                     }
//                 }

//                 for (auto* c = n->FirstChildElement(); c;
//                      c = c->NextSiblingElement())
//                     walk(c);
//             };

//         walk(el);
//     }

//     // ---- Step 2: Load discovered schemas via NXSD ----
//     SchemaLoader loader;
//     SchemaRegistry reg;

//     for (const auto& xsd : schemas) {
//         ASSERT_TRUE(std::filesystem::exists(xsd));
//         ASSERT_TRUE(loader.LoadFile(xsd, reg));
//     }

//     // ---- Step 3: Load discovered templates via IEPForge
//     iep::Walker walker(reg);

//     for (const auto& xml : templates) {
//         IterateTemplateDirectory(walker, reg, xml);
//     }
// }
