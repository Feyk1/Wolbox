# Firmware tests

| Directory | What it tests | Needs |
| :--- | :--- | :--- |
| `host/` | Pure `core` with CMake + CTest | GCC/Clang, no board |
| `target/` | NVS, HTTP and AP checks on the board | ESP-IDF + board |
| `hil/` | HTTP smoke: WiFi, heap, channels and the static UI | Board + LAN key |

## Host

```bash
../scripts/test-host.sh
```

- Builds `core` without ESP-IDF.
- One test per behavior; failures are tested too.
- `-Wall -Wextra -Wpedantic -Werror`.

## HIL

```bash
../scripts/test-hil.sh
```

The HIL smoke uses the LAN API; it does not need serial access. Flashing, reset
and the real wake are manual. Record the command and result in the pull request.
