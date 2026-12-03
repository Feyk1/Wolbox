# Project decisions (PDR)

> Important decisions that do **not** change the architecture: name, license,
> language, scope, delivery and limits. Architectural decisions live in
> `docs/adr/`.

## Rules

- Sequential numbering; never renumbered.
- An accepted PDR is not rewritten; it is replaced and marked `Superseded`.
- The index is updated in the same commit.
- If a decision turns out to be architectural, it is promoted to an ADR and linked.

## Index

| PDR | Decision | Status | Date |
| :--- | :--- | :--- | :--- |
| [PDR-001](#pdr-001) | Name and identity | Accepted | 2026-12-01 |
| [PDR-002](#pdr-002) | MIT license | Accepted | 2026-12-01 |
| [PDR-003](#pdr-003) | Language of code, docs and UI | Superseded by PDR-010 for UI | 2026-12-01 |
| [PDR-004](#pdr-004) | Supported chips | Accepted | 2026-12-01 |
| [PDR-005](#pdr-005) | UI scope | Superseded by PDR-011 for the screen list | 2026-12-01 |
| [PDR-007](#pdr-007) | Monorepo | Accepted | 2026-12-01 |
| [PDR-008](#pdr-008) | Public vs. internal and provenance | Accepted | 2026-12-01 |
| [PDR-009](#pdr-009) | v1 scope | Accepted | 2026-12-01 |
| [PDR-010](#pdr-010) | Bilingual UI, English default | Accepted | 2026-12-02 |
| [PDR-011](#pdr-011) | UI scope: five screens, no LED | Accepted | 2026-12-03 |

## Project PDRs

### PDR-001 — Wolbox name {#pdr-001}

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

The project needs a short name, pronounceable in Spanish and English, and
available as an identifier.

#### Decision

The project is called **Wolbox**. Lowercase identifiers: `wolbox`, C prefix
`wolbox_`, mDNS `wolbox.local`, SSID `Wolbox-XXXX`, repository `Wolbox`.

#### Alternatives considered

- **Aldaba:** clear in Spanish, less international.
- **Bellhop:** friendly, but less descriptive.
- **WoL Bridge:** descriptive, generic and hard to search for.

#### Consequences

- **Positive:** short, bilingual and related to WoL.
- **Negative:** it may be confused with an existing brand; reviewed before
  publishing.
- **Neutral:** the Telegram bot name is chosen by the user.

### PDR-002 — MIT license {#pdr-002}

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

The project is personal and publishable; a permissive and simple license is wanted.

#### Decision

**MIT** is used. Third-party code keeps its license and is documented in
`THIRD_PARTY_LICENSES.md` if incorporated.

#### Alternatives considered

- **Apache-2.0:** adds a patent grant and more formality.
- **GPL-3.0:** forces derivatives to be opened; not the goal.
- **No license:** prevents clear reuse.

#### Consequences

- **Positive:** easy to use and contribute to.
- **Negative:** there is no explicit patent protection.
- **Neutral:** it can be changed before publishing.

### PDR-003 — Language {#pdr-003}

- **Status:** Superseded by [PDR-010](#pdr-010) for the UI
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

The project is public-facing; code, commits and most external readers work in
English. Private planning is faster in Spanish.

#### Decision

- **Code, comments, commits, file names and branches:** English.
- **Public documentation** (README, usage guides, architecture, design, ADRs,
  PDRs, runbooks, testing, threat model, changelog): English.
- **Private documentation** (plan, progress log, process, internal notes):
  Spanish.
- **UI:** Spanish first, with keys prepared for English.
- **Logs and API errors:** English.

#### Consequences

- **Positive:** public docs are accessible to a wider audience; private planning
  stays fast.
- **Negative:** two languages to maintain and review.
- **Neutral:** the i18n structure is already planned.

### PDR-004 — Supported chips {#pdr-004}

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

The build matrix must be bounded without closing the door to cheap boards.

#### Decision

Supported: **ESP32, ESP32-S3, ESP32-C3 and ESP32-C6**. The connected board is an
**ESP32-D0WD-V3 rev v3.1, 4 MB flash, CH340** (`/dev/ttyUSB0`); PSRAM not needed
for v1.
The reference target is `esp32` + 4 MB. If another board is bought, an S3 with 8 MB
flash and PSRAM is recommended. Builds are published only for tested targets.

#### Consequences

- **Positive:** covers common and cheap boards.
- **Negative:** the CI matrix grows; not all targets are tested on hardware.
- **Neutral:** the real target is fixed with evidence, not by assumption.

### PDR-005 — UI scope {#pdr-005}

- **Status:** Superseded by [PDR-011](#pdr-011) for the screen list
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

The UI must allow configuration and diagnostics without a console, but must not
become a generic panel.

#### Decision

Six screens: **Status, Devices, Scan, Channels, LED and System**. No historical
charts, no multi-user, no customizable themes. PWA only in the Worker.

#### Consequences

- **Positive:** bounded scope, consistent with the brief.
- **Negative:** advanced features are left for later.
- **Neutral:** the UI is shared between LAN and Worker.

### PDR-007 — Monorepo {#pdr-007}

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

Firmware, Worker, UI, tools and docs change together and share contracts.

#### Decision

A **monorepo** with `firmware/`, `worker/`, `ui/`, `tools/`, `tests/` and `docs/`.
A single repository and one gate.

#### Consequences

- **Positive:** atomic contracts and changes; less friction.
- **Negative:** the repo grows and CI must split jobs.
- **Neutral:** each subproject has its own README and commands.

### PDR-008 — Public vs. internal {#pdr-008}

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

There are work notes, estimates and provenance of ideas that must not appear in
public documentation. At the same time, code and decisions must be auditable.

#### Decision

- **Public:** `README.md`, usage documentation, ADRs and changelog.
- **Internal:** the private plan, progress log, process notes and internal notes are not published.
- Public documentation **does not mention** the provenance of ideas or code from
  other projects.
- If third-party code is copied, its license notice is kept in the file and in
  `THIRD_PARTY_LICENSES.md`; that is not public documentation.
- Before publishing, internal notes are excluded.

#### Consequences

- **Positive:** clear separation and clean publication.
- **Negative:** links and exports must be reviewed before publishing.
- **Neutral:** decisions are explained on their merits, without internal
  attributions.

### PDR-009 — v1 scope {#pdr-009}

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decision makers:** Francisco Torres

#### Context

v1 must be bounded to avoid unbounded expansion.

#### Decision

**v1** includes wake, provisioning, configuration, API, UI, Telegram, scanning
and Worker. Firmware updates are done over USB.

#### Consequences

- **Positive:** a useful and bounded v1.
- **Negative:** remote access depends on the Worker; updates are over USB.
- **Neutral:** channels are independent.

### PDR-010 — Bilingual UI, English default {#pdr-010}

- **Status:** Accepted
- **Date:** 2026-12-02
- **Decision makers:** Francisco Torres

#### Context

The public documentation is in English and the setup page is the first contact
with the product. A Spanish-only UI is inconsistent with that audience, while
Spanish remains useful for the owner.

#### Decision

- The dashboard and the provisioning portal support **English and Spanish**.
- **English is the default**; the choice is stored locally.
- Every visible string uses the translation table; the API and setup messages
  also have both languages.
- This supersedes the "Spanish first" part of [PDR-003](#pdr-003).

#### Consequences

- **Positive:** the default matches the public docs; Spanish is still available.
- **Negative:** two dictionaries must stay in sync.
- **Neutral:** logs and API errors stay in English.

### PDR-011 — UI scope: five screens, no LED {#pdr-011}

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decision makers:** Francisco Torres

#### Context

The status LED profile was not used in v1 and the LED screen added scope without a
user. The shipped UI, the tests and the public contract must describe the same
product.

#### Decision

- The UI has five screens: **Status, Devices, Scan, Channels and System**.
- The LED screen and the status LED patterns are out of v1 scope.
- The public API and NVS documentation do not include `config/led` or the
  `led_type`/`led_pin` keys.

#### Consequences

- **Positive:** smaller scope and no unused screen.
- **Negative:** there is no local visual status without a browser; the serial log
  and the dashboard cover diagnostics.
- **Neutral:** the board hardware is unchanged.
