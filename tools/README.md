# Tools

| Herramienta | Estado | Para qué |
| :--- | :--- | :--- |
| `identify_board.py` | Listo | Lee chip, flash, MAC y sugiere target; no escribe. |
| `wol_probe.py` | Listo | Construye y envía un magic packet desde el host; `--target` acepta broadcast o unicast, `--wait` hace ping. Guía: `docs/guides/wol-test.md`. |
| `wol_listen.py` | Listo | Recibe y valida un magic packet real (102 bytes, 6×`FF`, 16×MAC). |
| `telegram_setup.py` | Listo | Configura el bot en la placa sin imprimir el token. |
| `flash.py` | Listo | Escribe bootloader/tabla/app y conserva NVS; `--merged` para instalación limpia; `--erase --yes` para borrar. |
| `provision_wifi.py` | Banco | Provisiona vía Windows/SSH; requiere `WIFI_SSID`, `WIFI_PASSWORD`, `WOLBOX_WINDOWS_HOST` y `WOLBOX_WINDOWS_USER`. |
| `fake_device.py` | Listo | Cliente WS falso para probar el Worker. |
| `mock_telegram/` | Listo | Mock de Bot API. |
| `hil/` | Listo | Arnés de pruebas en placa. |

Reglas:

- Ninguna herramienta toca eFuses.
- Ninguna borra la flash sin `--erase --yes`.
- Ninguna flashea un target distinto al detectado sin confirmación.
- Los secretos se leen del entorno o de un archivo, nunca de argumentos.
