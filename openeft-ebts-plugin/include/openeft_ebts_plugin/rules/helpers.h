#pragma once
#include <openeft_ebts_plugin/rules/data.h>

#include <optional>
#include <string>

/*
    EBTS / ANSI-NIST Rule Parsing Helpers
    ------------------------------------
    This header defines helper functions used by RuleBuilder
    for walking XSD/XML files from IEPD EBTS specifications.
*/

namespace OpenEFT::rules {

    std::optional<ParsedEbtsComment> ParseEbtsCommentLine(
        const std::string& line);
    std::optional<ParsedEbtsId> ParseEbtsId(std::string_view s);


}  // namespace OpenEFT::rules
