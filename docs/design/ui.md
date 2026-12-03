# Interface

> The UI lives on the ESP32 (LittleFS) and is also built for the Worker. The same
> base, two contexts: LAN without TLS and HTTPS at the edge.

## 1. Where the UI lives

| Context | URL | Notes |
| :--- | :--- | :--- |
| LAN | `http://<ip>/` or `http://wolbox.local/` | mDNS is advertised; some Android/Windows clients still need the IP |
| Worker | `https://<worker>.workers.dev/` | Real HTTPS, installable PWA |

The UI is served from `ui/dist`:

- `scripts/build-ui.sh` builds it and copies it to `firmware/data/`.
- `firmware/data/` → LittleFS (`storage`, 1 MB).
- `worker/public/` → Worker static assets.

The firmware mounts LittleFS on boot and serves `/` and `/assets/*` from the same
port 80 as the API. Assets carry a hash and immutable caching; `index.html` is not
cached. The UI does not require Bearer, but the API does.

## 2. PWA

- Served over HTTP from the device **is not** a secure context: there is no service
  worker or installation. It is used as a bookmark.
- Served by the Worker, it can be installed.
- The UI detects `window.isSecureContext` and hides the features that do not
  apply.

## 3. Screens

1. **Status** — WiFi, IP, active channels, last wake, uptime, heap, RSSI.
2. **Devices** — list with name and MAC; selection checkboxes; wake one, several
   or all; manual add.
3. **Scan** — ARP sweep with selection; manual add always available.
4. **Channels** — Telegram (token, chat, enable) and Worker (URL, token,
   enable); each card includes a collapsible setup guide.
5. **System** — restart, pairing with step-by-step help and API key on the LAN;
   the remote UI shows the Worker session instead.

### 3.1 UI states

Each screen must cover: loading, empty, error, success and disabled. An active
button is not shown if the API is not available.

### 3.2 Wake flow

1. The user checks one or more machines, or presses "Wake all".
2. "Wake all" asks for confirmation; multi-select uses a bar with
   "Wake selected".
3. The action is disabled while the request runs.
4. The API responds with one result per target (sent modes or error).
5. "Sent" is shown per machine plus a summary; failures can be retried without
   repeating the ones that already succeeded.
6. If the whole batch fails, the error is shown with a link to the WoL checks.

## 4. Telegram commands

| Command | Action |
| :--- | :--- |
| `/wol <name\|mac\|all>` | wake one or all |
| `/wol <a,b>` | wake the list |
| `/status` | status |
| `/devices` | list |
| `/add <name> <mac>` | add (auto mode) |
| `/add <name> <mac> <mode>` | add with explicit mode |
| `/scan` | sweep |
| `/reboot` | clean restart |
| `/help` | help |

WiFi is not touched via Telegram.

## 5. No screen

- QR on the label with `http://wolbox.local` (and the IP as fallback).
- The app shows the bot's `@user` and the Worker URL after configuring them.
- The AP is identified by `Wolbox-XXXX`; the PoP code is shown on the
  configuration screen.

## 6. Internationalization

- English is the default; Spanish is available. Keys live in a dictionary
  (`ui/src/lib/i18n.ts`).
- Every visible string in the dictionary; no hardcoded text.
- Same keys and placeholders in EN/ES.
- Dates, numbers and units according to the locale.
- The language is stored in `localStorage`; the setup portal has its own switch
  and defaults to English.

## 7. Accessibility

- Keyboard navigation and visible focus.
- Accessible names on buttons and icons.
- Sufficient contrast; do not rely on color alone.
- `prefers-reduced-motion` respected.
- Responsive at 390, 768 and 1440 px; no horizontal scroll.
- Forms with labels and associated error messages.

## 8. Design

- Clean style, like a home control panel.
- Components: status cards, device list, forms, channel badges.
- Lists share one panel: a header with select all, the selected count and the
  actions on the right, then the rows under a separator.
- Tokens: page background, one surface for the content panel and a second neutral
  layer for cards; 16 px panel radius and 12 px card radius; 42 px controls.
- State colours have a solid border and a tinted background; notices use a full
  border and tint, never a one-sided bar.
- Focus rings, text selection, caret and scrollbar follow the accent colour.
- The status grid is 2x2 at desktop width and one column on phones.
- No heavy UI dependencies; Svelte 5 + custom CSS.
- Light/dark theme according to `prefers-color-scheme`.
- Local icons (SVG), no CDN.

## 9. API client

- `ui/src/lib/api.ts` centralizes `fetch`, Bearer and errors.
- On LAN, the token is stored in `sessionStorage`; opening without a token shows a
  login gate. A 401 shows it again.
- On the Worker, the session is managed by the Worker (cookie/token); the UI does
  not handle the device token.
- Errors are translated into actionable messages; the stable code is kept for
  diagnostics.
- The UI does not use `localStorage` for the key: closing the tab forgets it.

## 10. Guide

Screenshots and a control-by-control walkthrough live in
[`docs/guides/dashboard.md`](../guides/dashboard.md).

## 11. Tests

- Vitest for UI logic (formatting and i18n).
- Manual browser review against a local API mock; the mock is not part of the
  repository.
- Human visual review: aesthetic judgment is not automated.
- On HIL: the real UI served by LittleFS and by the Worker.
