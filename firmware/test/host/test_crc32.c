#include "test_util.h"

#include "wolbox/crc32.h"

int main(void)
{
    CHECK_EQ_U32(0xCBF43926U, wolbox_crc32_ieee("123456789", 9U));
    CHECK_EQ_U32(0U, wolbox_crc32_ieee("", 0U));
    return 0;
}
