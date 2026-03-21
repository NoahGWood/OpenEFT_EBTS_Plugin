#include <openeft_ebts_plugin/profile/Profile.h>
#include <openeft_ebts_plugin/rules/helpers.h>
#include <tinyxml2.h>

#include <unordered_set>
#include <iostream>

namespace OpenEFT {

    void Profile::LoadFromCatalog(const std::filesystem::path& mpdPath) {
        if (!std::filesystem::exists(mpdPath)) {
            return;
        }
        if (mpdPath.extension() != ".xml") {
            return;
        }

        // ------------------------------------------------------------
        // Discover schemas + templates from MPD
        // ------------------------------------------------------------
        tinyxml2::XMLDocument doc;
        doc.LoadFile(mpdPath.string().c_str());
        auto* root = doc.RootElement();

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
                        m_Schemas.push_back(mpdPath.parent_path() / path);
                    }
                }

                if (local == "IEPSampleXMLDocument") {
                    if (const char* path = n->Attribute("c:pathURI")) {
                        std::string p = path;
                        if (p.ends_with("*"))
                            p.pop_back();
                        m_Templates.push_back(mpdPath.parent_path() / p);
                    }
                }

                for (auto* c = n->FirstChildElement(); c;
                     c = c->NextSiblingElement())
                    walk(c);
            };

        for (auto* el = root->FirstChildElement(); el;
             el = el->NextSiblingElement())
            walk(el);

        LoadSchemas();
        Compile();
    }
    void Profile::Compile() {
        m_Annotations = {};
        m_PresenceDB = {};
        m_Transactions.clear();
        m_TransactionRules.clear();

        BuildAnnotations();
        BuildPresenceDB();
        BuildRules();
    }
    void Profile::LoadSchemas() {
        for (const auto& xsd : m_Schemas) {
            if (std::filesystem::exists(xsd)) {
                m_Loader.LoadFile(xsd, m_Registry);
            }
        }
    }

    void Profile::BuildAnnotations() {
        for (const auto& path : m_Templates) {
            if (std::filesystem::is_directory(path)) {
                for (const auto& e :
                     std::filesystem::directory_iterator(path)) {
                    if (e.is_regular_file() && e.path().extension() == ".xml") {
                        WalkerPass1(this, e.path());
                    }
                }
            } else {
                WalkerPass1(this, path);
            }
        }
    }
    void Profile::BuildPresenceDB() {
        for (const auto& path : m_Templates) {
            if (std::filesystem::is_directory(path)) {
                for (const auto& e :
                     std::filesystem::directory_iterator(path)) {
                    if (e.is_regular_file() && e.path().extension() == ".xml") {
                        std::string tx = ExtractTxCodeFromFilename(e.path());
                        WalkerPass2(this, e.path(), tx);
                    }
                }
            } else {
                std::string tx = ExtractTxCodeFromFilename(path);
                WalkerPass2(this, path, tx);
            }
        }
    }
    void Profile::WalkerPass1(Profile* profile,
                              const std::filesystem::path& xml) {
        profile->m_Walker.WalkFile(xml, [&](const iep::WalkContext&,
                                            const iep::ElementVisit& ev) {
            std::optional<OpenEFT::rules::ParsedEbtsComment> parsed;
            for (const auto& line : ev.comments.lines) {
                parsed = OpenEFT::rules::ParseEbtsCommentLine(line);
                if (parsed)
                    break;
            }
            if (!parsed)
                return;

            nxsd::SchemaNodeRef ref{nxsd::SCHEMA_NODE_KIND::ELEMENT, ev.name};
            if (profile->m_Annotations.Get(ref)) {
                return;  // already annotated
            }
            OpenEFT::rules::EbtsFieldAnnotation ann;
            ann.ebts_id = parsed->ebts_id;
            ann.record_type = parsed->record_type;
            ann.requirement = parsed->requirement;
            if(parsed->cardinality.min.has_value()){
                ann.min_occurs = parsed->cardinality.min.value();
            }
            if(parsed->cardinality.max.has_value()){
                ann.max_occurs = parsed->cardinality.max.value();
            }
            profile->m_Annotations.Set(ref, std::move(ann));
        });
    }
    void Profile::WalkerPass2(Profile* profile,
                              const std::filesystem::path& xml,
                              const std::string& tx_code) {
        profile->m_PresenceDB.IncrementTemplate(tx_code);
        if (profile->m_TransactionRules.find(tx_code) ==
            profile->m_TransactionRules.end())
            profile->m_Transactions.push_back(tx_code);

        std::unordered_set<OpenEFT::rules::PresenceKey,
                           OpenEFT::rules::PresenceKeyHash>
            seen;

        profile->m_Walker.WalkFile(xml, [&](const iep::WalkContext&,
                                            const iep::ElementVisit& ev) {
            nxsd::SchemaNodeRef ref{nxsd::SCHEMA_NODE_KIND::ELEMENT, ev.name};
            if (auto* ann = profile->m_Annotations.Get(ref)) {
                seen.insert({ann->record_type, ann->ebts_id});
            }
        });

        for (const auto& k : seen) {
            profile->m_PresenceDB.Record(tx_code, k.record_type, k.ebts_id);
        }
    }
    void Profile::BuildRules() {
        for (uint16_t i=0; i < m_Transactions.size(); ++i) {
            const auto& tx = m_Transactions[i];
            m_TransactionRules[tx] = m_RuleBuilder.Build(tx, i, 1);
        }
    }

    const bool Profile::HasTransaction(const std::string& tx) const {
        return m_TransactionRules.find(tx) != m_TransactionRules.end();
    }

    const OpenEFT::rules::CompiledTransactionRuleSet* Profile::GetRules(
        const std::string& tx) const {
        auto it = m_TransactionRules.find(tx);
        if (it != m_TransactionRules.end()) {
            return &it->second;
        }
        return nullptr;
    }

    const OpenEFT::rules::EbtsAnnotStore& Profile::GetAnnotations() const{
        return m_Annotations;
    }
    const OpenEFT::rules::PresenceDB& Profile::GetPresenceDB() const{
        return m_PresenceDB;
    }
    const std::vector<std::string>& Profile::GetTransactions() const{
        return m_Transactions;
    }

}  // namespace OpenEFT