# Contributing

Issues and pull requests are welcome. Keep changes focused and include the tests
that prove them.

## Requirements

- Node 22 for the Worker and the UI.
- Python 3.12 for the tools and the documentation.
- Docker with the pinned ESP-IDF image for firmware builds.
- A board only for HIL checks; host tests do not need one.

## Before a pull request

```bash
./scripts/check.sh
./scripts/test-host.sh
cd worker && npm ci && npm test && npm run typecheck
cd ui && npm ci && npm test && npm run check && npm run build
./scripts/docs.sh build
```

- One change per commit; use a conventional message.
- Do not commit secrets, API keys, tokens, `.env` files or flash dumps.
- Do not include private configuration or real network details in examples.
- Update the public documentation when behavior changes.

## Scope

The public documentation describes Wake-on-LAN, the Worker relay, the dashboard
and the setup portal. Private planning notes are not part of this repository.
