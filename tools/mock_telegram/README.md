# Mock de Telegram (B10)

Servidor HTTP local que imita la Bot API para probar el canal sin red real.

## Endpoints previstos

| Método | Ruta | Respuesta |
| :--- | :--- | :--- |
| GET | `/bot<token>/getMe` | Bot con `@usuario` |
| GET | `/bot<token>/getUpdates` | Updates de fixture |
| POST | `/bot<token>/sendMessage` | Mensaje aceptado |
| GET | `/bot<token>/getUpdates` con token revocado | 401 |

## Escenarios

- Update autorizado y no autorizado.
- `/wol`, `/status`, `/devices`, `/add`, `/scan`, `/help`.
- `409`/`429` y reintento con backoff.
- Token revocado → 401 → el canal pasa a `ERROR`.
- Long polling con timeout y offset.

## Reglas

- Sin red real; fixtures deterministas.
- Sin secretos reales en los fixtures.
- El test real con BotFather es un smoke manual de 2 minutos.
