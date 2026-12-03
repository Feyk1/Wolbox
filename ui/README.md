# Wolbox UI

Svelte 5 + Vite + TypeScript. The same UI is built for:

- `firmware/data/` → LittleFS on the ESP32.
- `worker/public/` → static assets on the Worker.

## Commands

```bash
npm ci
npm run dev
npm run build
npm test
npm run check
```

## Structure

| Path | Content |
| :--- | :--- |
| `src/App.svelte` | Shell, language and navigation. |
| `src/pages/` | Status, Devices, Scan, Channels and System. |
| `src/lib/api.ts` | HTTP client, Bearer/cookie and errors. |
| `src/lib/i18n.ts` | English/Spanish dictionary. |
| `src/app.css` | Light/dark tokens, layout and components. |

## Rules

- No CDN or remote fonts.
- Every visible string comes from `i18n`.
- Responsive at 390, 768 and 1440 px; no horizontal scroll.
- The LAN UI does not use WebCrypto; HTTP is not a secure context.
