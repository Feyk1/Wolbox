# HIL smoke

The HIL smoke runs against a board on the LAN. It does not need serial access.

## Tests

- WiFi connected and heap available.
- Enabled channels online.
- Static UI served by the board.
- API key authentication.

## Requirements

- Board on the LAN with the API key.
- `WOLBOX_API_KEY` or `WOLBOX_API_KEY_FILE`.

## Command

```bash
./scripts/test-hil.sh
```

Flashing, reset and the real wake remain manual; record the result in the pull
request.
