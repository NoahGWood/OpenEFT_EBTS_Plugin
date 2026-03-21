#pragma once
#include <IEPForge/IEPForge.h>
#include <nxsd/nxsd.h>
#include <openeft_ebts_plugin/rules/RuleBuilder.h>
#include <openeft_ebts_plugin/rules/data.h>

#include <filesystem>
#include <vector>

namespace OpenEFT {
    class Profile {
      public:
        Profile()
            : m_Walker(m_Registry),
              m_RuleBuilder(m_Registry, m_Annotations, m_PresenceDB,
                            m_BuilderConfig) {}
        Profile(OpenEFT::rules::BuilderConfig cfg)
            : m_BuilderConfig(cfg),
              m_Walker(m_Registry),
              m_RuleBuilder(m_Registry, m_Annotations, m_PresenceDB,
                            m_BuilderConfig) {}


        const bool HasTransaction(const std::string& tx) const;
        const OpenEFT::rules::CompiledTransactionRuleSet* GetRules(
            const std::string& tx) const;
        const OpenEFT::rules::EbtsAnnotStore& GetAnnotations() const;
        const OpenEFT::rules::PresenceDB& GetPresenceDB() const;
        const std::vector<std::string>& GetTransactions() const;

        void LoadFromCatalog(const std::filesystem::path& mpdPath);
        void LoadOverride(const std::filesystem::path& p);
        void Compile();

      private:
        // XML
        std::vector<std::filesystem::path> m_Schemas;
        std::vector<std::filesystem::path> m_Templates;
        // Semantics
        nxsd::SchemaLoader m_Loader;
        nxsd::SchemaRegistry m_Registry;
        // XML Walking
        iep::Walker m_Walker;
        // Rules engine
        std::vector<std::string> m_Transactions;  // Tx identifiers
        std::unordered_map<std::string,
                           OpenEFT::rules::CompiledTransactionRuleSet>
            m_TransactionRules; // Actual rules as compiled
        std::unordered_map<std::string, OpenEFT::rules::CompiledTransactionRuleSet> overrides; // Rule overrides
        OpenEFT::rules::EbtsAnnotStore m_Annotations;
        OpenEFT::rules::PresenceDB m_PresenceDB;
        OpenEFT::rules::BuilderConfig m_BuilderConfig;
        OpenEFT::rules::TransactionRuleBuilder m_RuleBuilder;

        void LoadSchemas();
        void BuildAnnotations();
        void BuildPresenceDB();
        static void WalkerPass1(Profile* profile,
                                const std::filesystem::path& xml);
        static void WalkerPass2(Profile* profile,
                                const std::filesystem::path& xml,
                                const std::string& tx_code);
        void BuildRules();
    };
    // Helper fx
    inline static std::string ExtractTxCodeFromFilename(
        const std::filesystem::path& p) {
        // Template(FAUF)FederalApplicantUserFeeTransaction.xml
        std::string s = p.filename().string();
        auto l = s.find("Template(");
        if (l == std::string::npos)
            return "UNKNOWN";
        l += std::string("Template(").size();
        auto r = s.find(')', l);
        if (r == std::string::npos)
            return "UNKNOWN";
        return s.substr(l, r - l);
    }
}  // namespace OpenEFT
