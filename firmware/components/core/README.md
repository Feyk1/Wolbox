# Wolbox core

Lógica pura, sin cabeceras de ESP-IDF. Se compila en host con CMake + CTest y en
target dentro de un componente de ESP-IDF.

## Contenido actual

| Archivo | Responsabilidad |
| :--- | :--- |
| `wolbox/crc32.h` | CRC32 IEEE para configuración y metadatos. |
| `wolbox/mac.h` | Parseo, formato y validación de MAC. |
| `wolbox/wol.h` | Construcción del magic packet de 102 bytes. |

## Regla

Si necesitas incluir `esp_*.h` aquí, la lógica pertenece a `platform_esp`, no a
`core`. Los tests host deben compilar con GCC/Clang sin ESP-IDF.
