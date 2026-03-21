#include <openeft_ebts_plugin/rules/helpers.h>

#include <regex>

namespace OpenEFT::rules {

    std::optional<ParsedEbtsComment> ParseEbtsCommentLine(
        const std::string& line) {
        ParsedEbtsComment out{};

        // Extract mnemonic + EBTS ID
        static const std::regex idRegex(
            R"((?:\b([A-Z]{2,5})\s+)?([0-9]+)\.([0-9]{3,4}))");

        std::smatch m;
        if (!std::regex_search(line, m, idRegex))
            return std::nullopt;

        if (m[1].matched)
            out.mnemonic = m[1].str();

        out.record_type = static_cast<uint16_t>(std::stoi(m[2].str()));
        out.field_id = static_cast<uint16_t>(std::stoi(m[3].str()));
        out.ebts_id = m[2].str() + "." + m[3].str();

        // Everything after the EBTS ID
        std::string tail = line.substr(m.position(0) + m.length(0));

        // Normalize tail
        auto trim = [](std::string& s) {
            s.erase(0, s.find_first_not_of(" \t,"));
            s.erase(s.find_last_not_of(" \t") + 1);
        };

        trim(tail);

        // -------------------------
        // Requirement
        // -------------------------
        if (tail.find("Required") != std::string::npos)
            out.requirement = ebts::RULE_PRESENCE::MANDATORY;
        else if (tail.find("Optional") != std::string::npos)
            out.requirement = ebts::RULE_PRESENCE::OPTIONAL;
        else if (tail.find("Conditional") != std::string::npos)
            out.requirement = ebts::RULE_PRESENCE::CONDITIONAL;

        // -------------------------
        // Cardinality (0..9)
        // -------------------------
        static const std::regex cardRegex(R"(\(([0-9]+)\.\.([0-9]+)\))");

        if (std::regex_search(tail, m, cardRegex)) {
            out.cardinality.min = static_cast<uint32_t>(std::stoi(m[1].str()));
            out.cardinality.max = static_cast<uint32_t>(std::stoi(m[2].str()));
        }

        // -------------------------
        // Unbounded
        // -------------------------
        if (tail.find("Unbounded") != std::string::npos) {
            out.cardinality.min = 0;
            out.cardinality.max = UINT32_MAX;
        }

        return out;
    }
    std::optional<ParsedEbtsId> ParseEbtsId(std::string_view s) {
        // expects "2.016"
        auto dot = s.find('.');
        if (dot == std::string_view::npos)
            return std::nullopt;

        auto a = s.substr(0, dot);
        auto b = s.substr(dot + 1);

        // minimal validation
        if (a.empty() || b.empty())
            return std::nullopt;

        int rt = 0;
        int fid = 0;
        try {
            rt = std::stoi(std::string(a));
            fid = std::stoi(std::string(b));  // "016" -> 16
        } catch (...) {
            return std::nullopt;
        }

        if (rt < 0 || rt > 65535 || fid < 0 || fid > 65535)
            return std::nullopt;

        ParsedEbtsId out;
        out.record_type = static_cast<uint16_t>(rt);
        out.field_id = static_cast<uint16_t>(fid);
        return out;
    }
}  // namespace OpenEFT::rules
