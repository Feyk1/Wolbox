#include "test_util.h"

#include "wolbox/boot.h"

int main(void)
{
    wolbox_boot_state_t state = {0};

    wolbox_boot_state_on_boot(&state, false);
    CHECK(state.count == 1U);
    CHECK(state.dirty);
    CHECK(!state.force_ap);

    wolbox_boot_state_on_boot(&state, true);
    CHECK(state.count == 2U);
    CHECK(!state.force_ap);

    wolbox_boot_state_on_boot(&state, true);
    CHECK(state.count == 0U);
    CHECK(state.dirty);
    CHECK(state.force_ap);

    wolbox_boot_state_mark_clean(&state);
    CHECK(state.count == 0U);
    CHECK(!state.dirty);
    CHECK(!state.force_ap);

    wolbox_boot_state_on_boot(&state, false);
    CHECK(state.count == 1U);
    CHECK(!state.force_ap);

    return 0;
}
