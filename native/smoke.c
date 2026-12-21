#include "lifted.h"
#include <stdio.h>

static uint32_t call(Arc64Fn fn, uint8_t *state) {
    Arm64Ctx ctx = {0};
    ctx.x[0] = (uintptr_t)state;
    fn(&ctx);
    return (uint32_t)ctx.x[0];
}

int main(void) {
    uint8_t state[4096] = {0};
    uint32_t before = call(IsPaused, state);
    call(Pause, state);
    uint32_t counter;
    memcpy(&counter, state + 0x144, sizeof counter);
    uint32_t after = call(IsPaused, state);
    printf("IsPaused %u -> %u, contador %u\n", before, after, counter);
    // Constants come from the three-way comparison in this build.
    if (before != BEFORE || counter != COUNTER || after != AFTER) {
        fputs("Divergência em relação ao oráculo.\n", stderr);
        return 1;
    }
    return 0;
}
