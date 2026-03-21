#pragma once

#include <IEPForge/IEPForge.h>
#include <NTest.h>
#include <nnist/nnist.h>
#include <nxsd/nxsd.h>
#include <openeft_ebts_plugin/openeft_ebts_plugin.h>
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
using namespace OpenEFT::validator;


inline static nxsd::QName Q(std::string ns, std::string local) {
    return nxsd::QName{std::move(ns), std::move(local)};
}

inline static void AddSimpleType(
    nxsd::SchemaRegistry& reg, nxsd::QName name, nxsd::PrimitiveKind prim,
    std::optional<nxsd::ValueFacet> facets = std::nullopt) {
    nxsd::TypeNode t{};
    t.name = name;
    t.primitive = prim;
    t.facets = facets;
    reg.types[name] = std::move(t);
}

inline static void AddComplexType(nxsd::SchemaRegistry& reg, nxsd::QName name,
                           std::vector<nxsd::ElementNode> elements) {
    nxsd::TypeNode t{};
    t.name = name;
    t.elements = std::move(elements);
    reg.types[name] = std::move(t);
}