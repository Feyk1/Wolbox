# Architecture Decision Records

This directory contains the project's ADRs.

- Process and conventions: [`docs/04-decisions.md`](../04-decisions.md)
- Template: [`000-template.md`](000-template.md)

## Index

| ADR | Decision | Status | Date |
| :--- | :--- | :--- | :--- |
| [ADR-000](000-template.md) | Template | — | — |
| [ADR-001](adr-001-esp-idf.md) | ESP-IDF as the firmware framework | Accepted | 2026-12-01 |
| [ADR-002](adr-002-no-efuse.md) | No eFuse: obfuscated secrets and revocation | Accepted | 2026-12-01 |
| [ADR-003](adr-003-http-lan-tls-edge.md) | HTTP on the LAN and TLS at the edge | Accepted | 2026-12-01 |
| [ADR-004](adr-004-channels.md) | Two combinable channels and the user's Worker | Accepted | 2026-12-01 |
| [ADR-005](adr-005-core-platform.md) | Pure `core` and `platform` HAL | Accepted | 2026-12-01 |
| [ADR-006](adr-006-auth.md) | Bearer, PoP and deferred ECIES | Accepted | 2026-12-01 |
| [ADR-008](adr-008-config-transaction.md) | Transactional configuration and dirty-boot recovery | Accepted | 2026-12-01 |
| [ADR-009](adr-009-ui-stack.md) | Svelte 5 + Vite UI | Accepted | 2026-12-01 |
| [ADR-010](adr-010-worker.md) | Worker with a Durable Object and outbound WSS | Accepted | 2026-12-01 |

> Add one row per ADR. Do not renumber. Superseded ADRs keep their status.
