# Tests

Tests live next to the code they exercise. Board tests are opt-in and need the
LAN API key; they never write configuration, reboot or wake machines.

| Area | Command |
| :--- | :--- |
| Pure `core` | `./scripts/test-host.sh` |
| Worker | `cd worker && npm test && npm run typecheck` |
| UI | `cd ui && npm test && npm run check && npm run build` |
| Tools | `./scripts/test-tools.sh` |
| Contract (board) | `./scripts/test-contract.sh` |
| HIL smoke (board) | `./scripts/test-hil.sh` |
| Soak | `./scripts/soak.sh start`, `status`, `tail` |

## Board tests

Both scripts read `WOLBOX_BOARD`, `WOLBOX_API_KEY` or `WOLBOX_API_KEY_FILE`. They
skip when no board or key is available.

- Contract: checks the JSON shapes and auth error documented in
  `docs/design/protocol.md`.
- HIL smoke: checks WiFi, heap, enabled channels and the static UI.
- Not automated: flashing, reset and the real wake.

## Rules

- One test = one behavior; errors are tested too.
- No real network in unit tests.
- No secrets in fixtures.
- HIL and real wake need hardware and are recorded in the pull request.
