import { afterAll, expect, test } from "bun:test";
import { mkdtemp, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { prepare, run } from "./static_deps";
import { compare } from "./static_oracle";
import { codePage, recompile, verifiedInput } from "./static_recomp";

const dir = await mkdtemp(join(tmpdir(), "fcm26-static-"));
afterAll(() => rm(dir, { recursive: true, force: true }));
await prepare(dir);

// Independent ELF fixtures. Deliberately different calculations from the game.
async function assemble(target: string, body: string, flags = "ax") {
  await Bun.write(join(dir, "fixture.s"), `.text\nnop\n.section il2cpp,"${flags}",%progbits\n` + body);
  run(dir, "clang", "--target=" + target, "-c", "fixture.s", "-o", "fixture.o");
  return Buffer.from(await Bun.file(join(dir, "fixture.o")).arrayBuffer());
}

const arm64 = `
.org 0x2f4
ldrsh w8, [x0, #0x148]
ldrb w9, [x0, #0x6c]
eor w0, w8, w9
.rept 18
nop
.endr
ret
.org 0x3c8
ldrh w8, [x0, #0x5c]
add w8, w8, w1
fmov s0, w8
.rept 13
nop
.endr
ret
.org 0x40c
ldr w8, [x0, #0x144]
mvn w0, w8
nop
ret
`;
const elf64 = await assemble("aarch64-linux-gnu", arm64);
const page64 = codePage(elf64, "arm64", 0);
const armv7 = `
.arm
.org 0x848
ldrh r2, [r0, #0xc0]
ldrb r3, [r0, #0x4c]
eor r0, r2, r3
bx lr
.org 0x918
ldrh r2, [r0, #0x3c]
add r0, r2, r1
bx lr
.org 0x990
ldr r2, [r0, #0xbc]
mvn r0, r2
bx lr
.org 0x9a4
`;
async function page7(body = armv7) {
  return codePage(await assemble("armv7a-linux-gnueabihf", body), "armv7", 0);
}

test("rejects unknown builds, wrong ABIs and missing, non-executable or short sections", async () => {
  await expect(verifiedInput(join(dir, "fixture.o"), "arm64")).rejects.toThrow("SHA-256");
  expect(() => codePage(elf64, "armv7", 0)).toThrow("ELF inválido");
  const missing = Buffer.from(elf64);
  missing[missing.indexOf("il2cpp\0")] = 0;
  expect(() => codePage(missing, "arm64", 0)).toThrow("il2cpp ausente");
  const data = await assemble("aarch64-linux-gnu", ".byte 0\n");
  expect(() => codePage(data, "arm64", 0)).toThrow("fora da seção");
  const inert = await assemble("aarch64-linux-gnu", ".byte 0\n", "a");
  expect(() => codePage(inert, "arm64", 0)).toThrow("não executável");
});

test("a decoder stopping early cannot count as successful translation", async () => {
  const truncated = Buffer.from(page64);
  truncated.writeUInt32LE(0xffffffff, 0x2f8);
  await expect(recompile(dir, truncated)).rejects.toThrow("Tradução ARM64 incompleta");
});

test("rejects a decoded instruction the pinned translator cannot emit", async () => {
  const unsupported = await assemble("aarch64-linux-gnu", arm64.replace("mvn w0, w8", "rbit v0.16b, v0.16b"));
  await expect(recompile(dir, codePage(unsupported, "arm64", 0))).rejects.toThrow("Tradução ARM64 incompleta");
});

test("lifts every instruction and compiles an independent x86-64 shared object", async () => {
  expect(await recompile(dir, page64)).toEqual({ instructions: 43, translated: 3 });
  const so = Buffer.from(await Bun.file(join(dir, "libmatchengine.so")).arrayBuffer());
  expect(so.readUInt16LE(16)).toBe(3); // ET_DYN
  expect(so.readUInt16LE(18)).toBe(62); // EM_X86_64
  expect(so.includes("libunicorn")).toBe(false);
  const methods = await compare(dir, await page7());
  expect(methods.map(r => [r.name, r.cases])).toEqual([
    ["GetMatchTime", 131072], ["CatchupMod", 131072], ["IsPaused", 65536],
  ]);
}, 60_000);

test("rejects an ARMv7 disagreement and a loop even when Unicorn stops without an error", async () => {
  await recompile(dir, page64);
  const wrong = await page7(armv7.replace("add r0, r2, r1", "sub r0, r2, r1"));
  await expect(compare(dir, wrong)).rejects.toThrow("CatchupMod case 1 mismatch");
  const loop = await page7(armv7.replace("bx lr", "b ."));
  await expect(compare(dir, loop)).rejects.toThrow("did not return");
});

test("detects a wrong native function even when both original results agree", async () => {
  const wrong = await assemble("aarch64-linux-gnu", arm64.replace("eor w0", "orr w0"));
  await recompile(dir, codePage(wrong, "arm64", 0));
  await Bun.write(join(dir, "arm64.bin"), page64);
  await expect(compare(dir, await page7())).rejects.toThrow("GetMatchTime case 3 mismatch");
});

test("rejects native writes even when the returned value is correct", async () => {
  const write = arm64.replace("eor w0", "str w9, [x0]\neor w0").replace(".rept 18", ".rept 17");
  const elf = await assemble("aarch64-linux-gnu", write);
  await recompile(dir, codePage(elf, "arm64", 0));
  await Bun.write(join(dir, "arm64.bin"), page64);
  await expect(compare(dir, await page7())).rejects.toThrow("modified object");
});
