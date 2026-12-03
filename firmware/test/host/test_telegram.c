#include <string.h>

#include "test_util.h"

#include "wolbox/telegram.h"

int main(void)
{
    wolbox_telegram_request_t request;

    CHECK(wolbox_telegram_parse("/wol pc", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_WOL);
    CHECK(strcmp(request.arg1, "pc") == 0);
    CHECK(!request.has_mode);

    CHECK(wolbox_telegram_parse("/wol@wolbox_bot pc,tv broadcast", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_WOL);
    CHECK(strcmp(request.arg1, "pc,tv") == 0);
    CHECK(request.has_mode);
    CHECK(strcmp(request.mode, "broadcast") == 0);

    CHECK(wolbox_telegram_parse("/wol all unicast", &request));
    CHECK(strcmp(request.arg1, "all") == 0);
    CHECK(request.has_mode);
    CHECK(strcmp(request.mode, "unicast") == 0);

    CHECK(wolbox_telegram_parse("/add portatil AA:BB:CC:DD:EE:FF", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_ADD);
    CHECK(strcmp(request.arg1, "portatil") == 0);
    CHECK(strcmp(request.arg2, "AA:BB:CC:DD:EE:FF") == 0);
    CHECK(!request.has_mode);

    CHECK(wolbox_telegram_parse("/add tv AA:BB:CC:DD:EE:02 broadcast", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_ADD);
    CHECK(strcmp(request.arg1, "tv") == 0);
    CHECK(request.has_mode);
    CHECK(strcmp(request.mode, "broadcast") == 0);

    CHECK(wolbox_telegram_parse("/HELP", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_HELP);

    CHECK(wolbox_telegram_parse("/status", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_STATUS);

    CHECK(wolbox_telegram_parse("/tunnel", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_TUNNEL);

    CHECK(wolbox_telegram_parse("/doesnotexist", &request));
    CHECK(request.command == WOLBOX_TELEGRAM_UNKNOWN);

    CHECK(!wolbox_telegram_parse("", &request));
    CHECK(!wolbox_telegram_parse("wol pc", &request));
    CHECK(!wolbox_telegram_parse("/add solo-nombre", &request));
    CHECK(!wolbox_telegram_parse("/add", &request));
    CHECK(!wolbox_telegram_parse("/add tv AA:BB:CC:DD:EE:02 nope", &request));

    return 0;
}
