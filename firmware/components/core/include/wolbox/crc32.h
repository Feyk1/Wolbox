#ifndef WOLBOX_CRC32_H
#define WOLBOX_CRC32_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief CRC32 IEEE 802.3 (polynomial 0xEDB88320).
 *
 * @param data Bytes to hash; may be NULL only when len is zero.
 * @param len  Number of bytes.
 * @return CRC32 value.
 */
uint32_t wolbox_crc32_ieee(const void *data, size_t len);

#endif /* WOLBOX_CRC32_H */
