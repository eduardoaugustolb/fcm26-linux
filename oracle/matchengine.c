#include "lifted.h"
#include <stdio.h>
#include <stdlib.h>
#include <unicorn/unicorn.h>

#define CHECK(call) do { \
    uc_err err = (call); \
    if (err) { fprintf(stderr, "%s: %s\n", #call, uc_strerror(err)); exit(2); } \
} while (0)

enum { CODE = 0x10000, OBJECT = 0x10000000, STATE = 0x10001000, STOP = 0xdead0000 };
enum { Pause, GetMatchTime, CatchupMod, IsPaused };
static struct routine {
    const char *name;
    unsigned armv7, arm64, size64;
    Arc64Fn native;
    unsigned count, first, varied;
} methods[] = {
#include "routines.inc"
};

static struct machine {
    uc_engine *cpu;
    uc_context *initial;
    uint8_t code[65536], object[512];
    _Alignas(4096) uint8_t state[4096];
} armv7, arm64;
static uint32_t first_paused;

static void init(struct machine *vm, uc_arch arch, const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file || fread(vm->code, 1, sizeof vm->code, file) != sizeof vm->code) {
        fprintf(stderr, "Invalid code image: %s\n", path);
        exit(2);
    }
    fclose(file);
    CHECK(uc_open(arch, UC_MODE_ARM, &vm->cpu));
    CHECK(uc_mem_map(vm->cpu, CODE, sizeof vm->code, UC_PROT_READ | UC_PROT_EXEC));
    CHECK(uc_mem_write(vm->cpu, CODE, vm->code, sizeof vm->code));
    CHECK(uc_mem_map(vm->cpu, OBJECT, 4096, UC_PROT_READ));
    CHECK(uc_mem_map_ptr(vm->cpu, STATE, sizeof vm->state, UC_PROT_READ | UC_PROT_WRITE, vm->state));
    CHECK(uc_mem_map(vm->cpu, STOP, 4096, UC_PROT_EXEC));
    if (arch == UC_ARCH_ARM) {
        uint32_t fpexc = 0x40000000;
        CHECK(uc_reg_write(vm->cpu, UC_ARM_REG_FPEXC, &fpexc));
    }
    CHECK(uc_context_alloc(vm->cpu, &vm->initial));
    CHECK(uc_context_save(vm->cpu, vm->initial));
}

static uint32_t original(struct machine *vm, int id, uint64_t arg, uint64_t object) {
    uc_engine *cpu = vm->cpu;
    struct routine *r = &methods[id];
    int wide = vm == &arm64;
    uint64_t lr = STOP, pc = 0, value = 0;
    CHECK(uc_context_restore(cpu, vm->initial));
    if (object == OBJECT) CHECK(uc_mem_write(cpu, OBJECT, vm->object, sizeof vm->object));
    CHECK(uc_reg_write(cpu, wide ? UC_ARM64_REG_X0 : UC_ARM_REG_R0, &object));
    CHECK(uc_reg_write(cpu, wide ? UC_ARM64_REG_X1 : UC_ARM_REG_R1, &arg));
    CHECK(uc_reg_write(cpu, wide ? UC_ARM64_REG_X30 : UC_ARM_REG_LR, &lr));
    CHECK(uc_emu_start(cpu, CODE + (wide ? r->arm64 : r->armv7), STOP, 0, 80));
    CHECK(uc_reg_read(cpu, wide ? UC_ARM64_REG_PC : UC_ARM_REG_PC, &pc));
    if (pc != STOP) {
        fprintf(stderr, "%s ARM%d case %u did not return\n", r->name, wide ? 64 : 32, r->count);
        exit(2);
    }
    int reg = id == CatchupMod ? UC_ARM64_REG_S0 : UC_ARM64_REG_W0;
    CHECK(uc_reg_read(cpu, wide ? reg : UC_ARM_REG_R0, &value));
    return (uint32_t)value;
}

static uint32_t native(int id, unsigned arg, uint8_t *object) {
    struct routine *r = &methods[id];
    Arm64Ctx ctx = {0};
    ctx.x[0] = (uintptr_t)object;
    ctx.x[1] = arg;
    r->native(&ctx);

    // --pc-notes distinguishes reaching a RET from falling off the generated C.
    uint32_t last = 0;
    if (ctx.pc >= r->arm64 && ctx.pc <= r->arm64 + r->size64 - 4)
        memcpy(&last, arm64.code + ctx.pc, 4);
    if (last != 0xd65f03c0) {
        fprintf(stderr, "%s case %u: missing RET\n", r->name, r->count);
        exit(2);
    }
    return id == CatchupMod ? ctx.q[0].u32[0] : (uint32_t)ctx.x[0];
}

static void compare(int id, uint32_t a, uint32_t b, uint32_t host) {
    struct routine *r = &methods[id];
    // ARMv7 extends the short. The host must still reproduce all 32 bits of W0.
    if (b != host || (id == GetMatchTime ? (uint16_t)a != (uint16_t)b : a != b)) {
        fprintf(stderr, "%s case %u mismatch: ARMv7=%08x ARM64=%08x x86-64=%08x\n",
                r->name, r->count, a, b, host);
        exit(1);
    }
    if (!r->count) r->first = host;
    r->varied |= host != r->first;
    r->count++;
}

static void trial(int id, unsigned arg) {
    uint8_t object[sizeof arm64.object];
    memcpy(object, arm64.object, sizeof object);
    uint32_t a = original(&armv7, id, arg, OBJECT);
    uint32_t b = original(&arm64, id, arg, OBJECT);
    compare(id, a, b, native(id, arg, object));
    if (memcmp(object, arm64.object, sizeof object)) {
        fprintf(stderr, "%s modified object\n", methods[id].name);
        exit(2);
    }
}

static void check_state(const uint8_t *actual, unsigned offset, uint32_t word) {
    uint8_t expected[sizeof arm64.state];
    memset(expected, 0xa5, sizeof expected);
    memcpy(expected + offset, &word, 4);
    if (memcmp(actual, expected, sizeof expected)) {
        fprintf(stderr, "Pause -> IsPaused unexpected write around %08x\n", word);
        exit(1);
    }
}

static void pause_sequence(uint32_t word) {
    uint8_t host[sizeof arm64.state];
    memset(armv7.state, 0xa5, sizeof armv7.state);
    memset(arm64.state, 0xa5, sizeof arm64.state);
    memcpy(armv7.state + 0xbc, &word, 4);
    memcpy(arm64.state + 0x144, &word, 4);
    memcpy(host, arm64.state, sizeof host);
    original(&armv7, Pause, 0, STATE);
    original(&arm64, Pause, 0, STATE);
    native(Pause, 0, host);

    // A void method is compared by the changed word and every surrounding byte.
    uint32_t a, b, h;
    memcpy(&a, armv7.state + 0xbc, 4);
    memcpy(&b, arm64.state + 0x144, 4);
    memcpy(&h, host + 0x144, 4);
    check_state(armv7.state, 0xbc, a);
    check_state(arm64.state, 0x144, b);
    check_state(host, 0x144, h);
    if (a == word) {
        fprintf(stderr, "Pause did not change the counter for %08x\n", word);
        exit(1);
    }
    compare(Pause, a, b, h);

    // Reset registers only. The getter sees the same memory the writer left.
    uint32_t paused = original(&armv7, IsPaused, 0, STATE);
    if (word == 0) first_paused = paused;
    if (paused != original(&arm64, IsPaused, 0, STATE) || paused != native(IsPaused, 0, host)) {
        fprintf(stderr, "Pause -> IsPaused mismatch for %08x\n", word);
        exit(1);
    }
    check_state(armv7.state, 0xbc, a);
    check_state(arm64.state, 0x144, b);
    check_state(host, 0x144, h);
}

int main(void) {
    init(&armv7, UC_ARCH_ARM, "armv7.bin");
    init(&arm64, UC_ARCH_ARM64, "arm64.bin");
    for (unsigned i = 0; i < 65536; i++) {
        uint16_t ticks = i;
        memcpy(armv7.object + 0xc0, &ticks, 2);
        memcpy(arm64.object + 0x148, &ticks, 2);
        for (unsigned flag = 0; flag < 2; flag++) {
            armv7.object[0x4c] = arm64.object[0x6c] = flag;
            trial(GetMatchTime, 0);
        }
        armv7.object[0x3c] = arm64.object[0x5c] = i & 255;
        armv7.object[0x3d] = arm64.object[0x5d] = i >> 8;
        trial(CatchupMod, 0);
        trial(CatchupMod, 1);

        uint32_t word = i * 0x9e3779b1u; // Odd multiplier gives distinct 32-bit words.
        memcpy(armv7.object + 0xbc, &word, 4);
        memcpy(arm64.object + 0x144, &word, 4);
        trial(IsPaused, 0);
        static const uint32_t edges[] = { 0, UINT32_MAX, 1, INT32_MAX, 0x80000000 };
        pause_sequence(i < sizeof edges / sizeof edges[0] ? edges[i] : word);
    }
    for (unsigned i = 0; i < sizeof methods / sizeof methods[0]; i++) {
        if (!methods[i].varied) {
            fprintf(stderr, "%s: constant result\n", methods[i].name);
            return 2;
        }
        printf("%s %u\n", methods[i].name, methods[i].count);
    }
    // The first input in both suites is zero. Export the three agreed values.
    printf("probe %u %u %u\n", methods[IsPaused].first, methods[Pause].first, first_paused);
    CHECK(uc_context_free(armv7.initial));
    CHECK(uc_context_free(arm64.initial));
    CHECK(uc_close(armv7.cpu));
    CHECK(uc_close(arm64.cpu));
    return 0;
}
