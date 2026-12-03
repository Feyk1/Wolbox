# ADR-009 — Svelte 5 + Vite UI, shared between LAN and Worker

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** Six screens must be served from LittleFS and from the Worker, with
  a small bundle, clear states and a single codebase.

## Context

Options:

1. **Svelte 5 + Vite + TypeScript.**
2. **React + Vite + TypeScript.**
3. **Preact + Vite.**
4. **Vanilla TS + Vite.**
5. **HTML/CSS/JS without a build.**

The UI is not large (status, devices, scan, channels, LED, system), but it has
forms, loading/error states and i18n. The bundle must fit in LittleFS and
work in a mobile browser.

## Decision

We use **Svelte 5 + Vite + TypeScript**:

- Small components and simple reactivity.
- Small bundle compared to React.
- A single `ui/` project that builds to `firmware/data/` and `worker/public/`.
- Custom CSS, without a heavy component library.
- i18n with an ES dictionary and keys prepared for EN.
- No PWA on the LAN; PWA only when served from the Worker.

## Considered alternatives

### Alternative A — React

**Advantages:** ecosystem and familiarity.

**Drawbacks:** larger bundle and more dependencies for six screens; it does not
add anything Svelte does not solve here.

**Rejected because:** the cost/benefit is not worth it at this size.

### Alternative B — Vanilla TS + Vite

**Advantages:** zero framework, minimal bundle.

**Drawbacks:** manual state management and updates; more code and more
errors in forms and states.

**Rejected because:** the UI is not small enough to justify it.

### Alternative C — HTML/CSS/JS without a build

**Advantages:** deployment simplicity.

**Drawbacks:** no types, no components, no hot reload; hard to maintain
six screens and share with the Worker.

**Rejected because:** the project already has Node and Vite does not add real friction.

## Consequences

### Positive

- Small bundle and a good mobile experience.
- Types and reusable components.
- A single UI for LAN and Worker.
- Easy to test with Vitest/Playwright.

### Negative

- Svelte 5 is relatively new; versions must be pinned.
- The user must know Svelte or learn it.
- The build adds a step before flashing.

### Neutral

- The UI does not use WebCrypto on the LAN (ADR-006).
- The same `dist` is copied to two destinations.
- The PWA is enabled only on the Worker.

## Implementation notes

- `ui/` with Vite; `npm run build` generates `dist/`.
- Copy script to `firmware/data/` and `worker/public/`.
- `ui/src/lib/api.ts` centralizes fetch/Bearer/errors.
- `ui/src/lib/i18n/` with ES; EN when decided.
- Playwright at 390/768/1440; Vitest for logic.
- No CDN or remote fonts.

## Review and model

- **Human review:** yes, visual and accessibility.
- **Profile:** specialist for UI; standard for integration.
- **Stop condition:** when the six screens and their states are tested.

## References

- `docs/design/ui.md`.
- `docs/design/protocol.md`.

## Implementation note (2026-12-03)

The shipped UI has five screens; [PDR-011](../project-decisions.md#pdr-011)
removed the LED screen. It is bilingual English/Spanish with
`ui/src/lib/i18n.ts` and is tested with Vitest. The Svelte + Vite decision is
unchanged.
