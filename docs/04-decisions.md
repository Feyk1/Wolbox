# 04 — Decisions (ADR)

> **How to use this document.** Every decision that is costly to reverse is documented in an **Architecture Decision Record (ADR)**. This file explains the process and keeps the index; the ADRs live in `docs/adr/`.

## 1. What an ADR is

An ADR is a short document that captures:

- the **context** and the force that requires a decision;
- the **decision** made;
- the **alternatives** considered and why they were discarded;
- the positive, negative and neutral **consequences**.

It is not an exhaustive design document or a tutorial. It is the memory of **why** the system is the way it is.

## 2. When to write one

Write an ADR if the decision:

- is **costly or impossible to reverse** (database, public protocol, cryptography);
- affects **several components or teams**;
- changes a **public contract** or a data format;
- introduces a **critical dependency** or a license;
- has **security, privacy or compliance** implications;
- resolves a **trade-off** that someone will question in six months.

Do not write an ADR for:

- local implementation details;
- decisions reversible within an hour;
- code style (it goes to the handbook);
- plan tasks (they go to the plan and the log).

## 3. Lifecycle

| Status | Meaning |
| :--- | :--- |
| **Proposed** | Under discussion; not implemented yet. |
| **Accepted** | Decided and implemented (or being implemented). |
| **Deprecated** | No longer recommended, but not replaced. |
| **Superseded by ADR-XXX** | Replaced by another ADR. |

Rules:

- An accepted ADR **is not rewritten**. If the decision changes, a new one is created to replace it and the previous one's status is updated.
- A proposed ADR may change until it is accepted.
- The date is that of the decision, not that of the last edit.
- The index is updated in the same commit.

## 4. Names and numbering

```text
docs/adr/
├── README.md
├── 000-template.md
├── adr-001-short-title.md
├── adr-002-another-decision.md
└── adr-003-replaces-002.md
```

- Format: `adr-NNN-english-slug.md`.
- `NNN` is sequential and **never reused**.
- The slug is short, in English and descriptive.
- The title inside the file is `ADR-NNN — Title`.
- Use `scripts/new-adr.sh "Title"` to create the next one.

## 5. Index

| ADR | Decision | Status | Date |
| :--- | :--- | :--- | :--- |
| [ADR-000](adr/000-template.md) | Template | — | — |
| [ADR-001](adr/adr-001-esp-idf.md) | ESP-IDF as the firmware framework | Accepted | 2026-12-01 |
| [ADR-002](adr/adr-002-no-efuse.md) | No eFuse: obfuscated secrets and revocation | Accepted | 2026-12-01 |
| [ADR-003](adr/adr-003-http-lan-tls-edge.md) | HTTP on the LAN and TLS at the edge | Accepted | 2026-12-01 |
| [ADR-004](adr/adr-004-channels.md) | Two combinable channels and the user's Worker | Accepted | 2026-12-01 |
| [ADR-005](adr/adr-005-core-platform.md) | Pure `core` and `platform` HAL | Accepted | 2026-12-01 |
| [ADR-006](adr/adr-006-auth.md) | Bearer, PoP and deferred ECIES | Accepted | 2026-12-01 |
| [ADR-008](adr/adr-008-config-transaction.md) | Transactional configuration and dirty boots | Accepted | 2026-12-01 |
| [ADR-009](adr/adr-009-ui-stack.md) | Svelte 5 + Vite UI | Accepted | 2026-12-01 |
| [ADR-010](adr/adr-010-worker.md) | Worker with Durable Object and outbound WSS | Accepted | 2026-12-01 |

> Add one row per ADR. Replaced ADRs stay in the table with their status.

## 6. Template

Copy `docs/adr/000-template.md` or use this structure:

```markdown
# ADR-NNN — Title

- **Date:** YYYY-MM-DD
- **Status:** Proposed | Accepted | Deprecated | Superseded by ADR-XXX
- **Decision makers:** ...
- **Project context:** ...

## Context

What problem or force requires a decision? What constraints apply?

## Decision

What we decided, in one or two paragraphs.

## Alternatives considered

### Alternative A — ...

**Advantages:**
- ...

**Drawbacks:**
- ...

**Discarded because:** ...

### Alternative B — ...

## Consequences

### Positive
- ...

### Negative
- ...

### Neutral
- ...

## Implementation notes

- ...

## Review and model

- **Human line-by-line review:** yes/no — what exactly.
- **Critical delta:** files or modules that need the advanced model.
- **Model profile:** advanced/standard; escalate if ...
- **Stop condition:** when the critical delta is done, return to basic/standard.

## References

- ...
```

## 7. How to replace an ADR

1. Create the new ADR with the updated decision.
2. In the new one, explain why it replaces the previous one.
3. In the previous one, change the status to `Superseded by ADR-XXX` and add a line at the top:

   ```markdown
   > Superseded by ADR-012 (docs/adr/adr-012-new-decision.md) on YYYY-MM-DD.
   ```

4. Update the index.
5. Do not delete the previous one: history matters.

## 8. Examples of decisions that deserve an ADR

- Main language, framework or runtime.
- Database and persistence model.
- Communication protocol (REST, WebSocket, gRPC, queues).
- Authentication and authorization.
- Migration or compatibility strategy.
- Encryption, signing, key management.
- Infrastructure and deployment model.
- Critical dependency or license.
- Testing strategy (for example, SQLite in tests and Postgres in production).
- Format of a public contract or file.

## 9. Review

Before accepting an ADR:

- The context explains the real force, not only the solution.
- The decision is one clear sentence.
- There is at least one real alternative, with advantages and drawbacks.
- The negative consequences are written down, not hidden.
- The implementation is feasible under current constraints.
- The status and date are correct.
- The index is up to date.
- If it affects security or data, it is reviewed.

## 10. Relationship with other documents

| Document | Relationship |
| :--- | :--- |
| `docs/01-architecture.md` | Summarizes the decisions and links to the ADRs. |
| `docs/project-decisions.md` | PDRs: important decisions that do not change the architecture. |
| `CHANGELOG.md` | Only if the decision changes user-visible behavior. |

## 11. PDRs — non-architectural decisions

Not every important decision is architectural. The name, the license, the documentation language, the demo delivery, exclusions or the non-conformance policy deserve a record, but not an ADR.

| | ADR | PDR |
| :--- | :--- | :--- |
| Changes the architecture | Yes | No |
| Examples | Runtime, database, protocol, security | Name, license, language, demo, exclusions |
| Where it lives | `docs/adr/` | `docs/project-decisions.md` |
| Numbering | `ADR-NNN` | `PDR-NNN` |

Rules:

- A PDR uses the same rigor (context, alternatives, consequences) with a lighter format.
- Sequential numbering; never renumbered.
- An accepted PDR is not rewritten; it is replaced and marked `Superseded`.
- If the decision turns out to be architectural, it is promoted to an ADR and linked.
- Index and PDRs: `docs/project-decisions.md`.

Typical examples: name and identity, license, public/internal language, demo delivery format, non-conformance declaration and limits, model policy.
