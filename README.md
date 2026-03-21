
# OpenEFT_EBTS_Plugin

**EBTS / CJIS rules and validation plugin for OpenEFT**

`OpenEFT_EBTS_Plugin` is an OpenEFT plugin that enforces FBI EBTS (Electronic Biometric Transmission Specification) and CJIS data rules using official NIEM XML IEPDs as the authoritative source of truth.

Rather than hardcoding field rules, constraints, and validation logic, this plugin derives its behavior directly from EBTS IEPDs, processed through **IEPForge** and **NXSD**, ensuring correctness, traceability, and long-term maintainability as specifications evolve.

---

## Goals

- Enforce **EBTS / CJIS rules** accurately and consistently
- Use **official XML IEPDs** as the canonical rule source
- Eliminate hand-maintained validation logic
- Enable **auditable, spec-aligned** enforcement
- Support future EBTS and NIEM revisions with minimal code changes

---

## Architecture Overview

```

EBTS XML IEPD
│
▼
IEPForge
│
▼
NXSD
│
▼
Rule Graph / Constraints
│
▼
OpenEFT Validation Pipeline

```

### Key Concepts

- **IEPD-driven**: Rules come from XML, not code
- **Schema-first**: XSD and NIEM semantics define structure and constraints
- **Composable**: Integrates cleanly into OpenEFT’s plugin system
- **Deterministic**: Same input → same validation outcome

---

## Responsibilities

This plugin is responsible for:

- Loading EBTS IEPDs and associated XSDs
- Translating schema constraints into executable validation rules
- Enforcing:
  - Required / optional fields
  - Enumerations and code tables
  - Cardinality and structural constraints
  - EBTS-specific semantic rules
- Reporting validation results in OpenEFT-native formats

---

## Non-Goals

This plugin does **not**:

- Define EBTS schemas manually
- Replace NXSD or IEPForge
- Perform transport, encryption, or CJIS policy enforcement
- Act as a UI or workflow engine

---

## Integration with OpenEFT

The plugin is designed to slot into OpenEFT’s validation and processing pipeline

---

## 🗂 Repository Structure

```
OpenEFT_EBTS_Plugin/
├── include/
│   └── openeft/
│       └── ebts/
│           ├── Plugin.h
│           ├── Validator.h
│           ├── RuleGraph.h
│           └── Types.h
├── src/
│   ├── Plugin.cpp
│   ├── Validator.cpp
│   └── RuleGraph.cpp
├── data/
│   └── iepd/
│       └── ebts/
├── tests/
│   └── validation/
├── CMakeLists.txt
└── README.md
```

---

## Versioning Strategy

* Plugin versions track **EBTS specification compatibility**
* EBTS revisions are treated as **data updates**, not code rewrites
* Backward compatibility is maintained where possible

Example:

```
Plugin v1.2.0 → EBTS 11.2
Plugin v2.0.0 → EBTS 12.0
```

---

## 🧪 Testing Philosophy

* Schema-derived rule tests
* Round-trip validation (XML → rules → validation → report)
* Regression tests per EBTS revision
* Zero tolerance for silent rule drift

---

## Compliance & Auditability

* Rules are traceable back to specific IEPD/XSD sources
* No opaque or undocumented validation logic
* Designed to support CJIS-aligned review and audit workflows

---

## License

This plugin is licensed under the same terms as OpenEFT unless otherwise noted.

---

## Related Projects

* **OpenEFT** – Core transaction and validation framework
* **NXSD** – XSD parsing and schema processing engine
* **IEPForge** – IEPD ingestion, normalization, and tooling

---

## Status

**Active development**

Initial focus:

* EBTS 11.x
* Core transaction types
* Structural and semantic rule enforcement
