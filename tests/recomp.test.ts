import { afterAll, expect, test } from "bun:test";
import { cp, mkdtemp, rename, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { prepare, run } from "../recomp/toolchain";
import { compileSmoke } from "../recomp/build";
import { compare } from "../oracle/compare";
import { codeImage, verifiedInput } from "../recomp/inputs";
import { recompile } from "../recomp/translate";

const dir = await mkdtemp(join(tmpdir(), "fcm26-static-"));
afterAll(() => rm(dir, { recursive: true, force: true }));
await prepare(dir);

test("runs the ARMv7 reference suite with the same pinned Unicorn", async () => {
  const cwd = join(import.meta.dir, "..");
  const path = resolve(process.env.FCM26_ARMV7_SO ?? join(cwd, "extracted/native-full/lib/armeabi-v7a/libil2cpp.so"));
  const env = { PATH: process.env.PATH, PYTHONPATH: dir, FCM26_ARMV7_SO: path };
  if (process.env.FCM26_ARMV7_SO !== undefined || await Bun.file(path).exists())
    await verifiedInput(path, "armv7", dir);
  const result = Bun.spawnSync(["python3", "-BS", "-m", "unittest", "discover", "-s", "tools"], {
    cwd, env, timeout: 150_000, stdout: "inherit", stderr: "inherit",
  });
  expect(result.exitCode).toBe(0);
}, 160_000);

// Independent ELF fixtures. Deliberately different calculations from the game.
async function assemble(target: string, body: string, flags = "ax") {
  await Bun.write(join(dir, "fixture.s"), `.text\nnop\n.section il2cpp,"${flags}",%progbits\n` + body);
  run(dir, "clang", "--target=" + target, "-c", "fixture.s", "-o", "fixture.o");
  return Buffer.from(await Bun.file(join(dir, "fixture.o")).arrayBuffer());
}

const arm64 = `
.org 0x834
ldr w8, [x0, #0x144]
eor w8, w8, #0xff
str w8, [x0, #0x144]
ret
.org 0x62f4
ldrsh w8, [x0, #0x148]
ldrb w9, [x0, #0x6c]
eor w0, w8, w9
.rept 18
nop
.endr
ret
.org 0x63c8
ldrh w8, [x0, #0x5c]
add w8, w8, w1
fmov s0, w8
.rept 13
nop
.endr
ret
.org 0x640c
ldr w8, [x0, #0x144]
mvn w0, w8
nop
ret
`;
const elf64 = await assemble("aarch64-linux-gnu", arm64);
const image64 = codeImage(elf64, "arm64", 0);
const armv7 = `
.arm
.org 0x2a0
ldr r2, [r0, #0xbc]
eor r2, r2, #0xff
str r2, [r0, #0xbc]
bx lr
.org 0xb848
ldrh r2, [r0, #0xc0]
ldrb r3, [r0, #0x4c]
eor r0, r2, r3
bx lr
.org 0xb918
ldrh r2, [r0, #0x3c]
add r0, r2, r1
bx lr
.org 0xb990
ldr r2, [r0, #0xbc]
mvn r0, r2
bx lr
.org 0xb9a4
`;
async function image7(body = armv7) {
  return codeImage(await assemble("armv7a-linux-gnueabihf", body), "armv7", 0);
}

test("rejects unknown builds, wrong ABIs and missing, non-executable or short sections", async () => {
  await expect(verifiedInput(join(dir, "fixture.o"), "arm64", dir)).rejects.toThrow("SHA-256");
  expect(() => codeImage(elf64, "armv7", 0)).toThrow("ELF inválido");
  const missing = Buffer.from(elf64);
  missing[missing.indexOf("il2cpp\0")] = 0;
  expect(() => codeImage(missing, "arm64", 0)).toThrow("il2cpp ausente");
  const data = await assemble("aarch64-linux-gnu", ".byte 0\n");
  expect(() => codeImage(data, "arm64", 0)).toThrow("fora da seção");
  const inert = await assemble("aarch64-linux-gnu", ".byte 0\n", "a");
  expect(() => codeImage(inert, "arm64", 0)).toThrow("não executável");
});

test("a decoder stopping early cannot count as successful translation", async () => {
  const truncated = Buffer.from(image64);
  truncated.writeUInt32LE(0xffffffff, 0x62f8);
  await expect(recompile(dir, truncated)).rejects.toThrow("Tradução ARM64 incompleta");
});

test("rejects a decoded instruction the pinned translator cannot emit", async () => {
  const unsupported = await assemble("aarch64-linux-gnu", arm64.replace("mvn w0, w8", "rbit v0.16b, v0.16b"));
  await expect(recompile(dir, codeImage(unsupported, "arm64", 0))).rejects.toThrow("Tradução ARM64 incompleta");
});

test("lifts every instruction and compiles an independent x86-64 shared object", async () => {
  expect(await recompile(dir, image64)).toEqual({ instructions: 47, translated: 4 });
  const so = Buffer.from(await Bun.file(join(dir, "libmatchengine.so")).arrayBuffer());
  expect(so.readUInt16LE(16)).toBe(3); // ET_DYN
  expect(so.readUInt16LE(18)).toBe(62); // EM_X86_64
  expect(so.includes("libunicorn")).toBe(false);
  const verification = await compare(dir, await image7());
  expect(verification.methods.map(r => [r.name, r.cases])).toEqual([
    ["Pause", 65536], ["GetMatchTime", 131072], ["CatchupMod", 131072], ["IsPaused", 65536],
  ]);
  expect(verification.probe).toEqual({ before: 0xffffffff, counter: 255, after: 0xffffff00 });
  compileSmoke(dir, verification);
  const relocated = await mkdtemp(join(dir, "build with spaces "));
  const smoke = join(relocated, "fcm26-smoke");
  await rename(join(dir, "fcm26-smoke"), smoke);
  expect(() => run(dir, smoke)).toThrow("libmatchengine.so");
  await cp(join(dir, "libmatchengine.so"), join(relocated, "libmatchengine.so"));
  expect(run(dir, smoke)).toContain("4294967295 -> 4294967040");
  verification.probe.counter++;
  compileSmoke(dir, verification);
  expect(() => run(dir, "./fcm26-smoke")).toThrow("Divergência");
}, 60_000);

test("rejects an ARMv7 disagreement and a loop even when Unicorn stops without an error", async () => {
  await recompile(dir, image64);
  const wrong = await image7(armv7.replace("add r0, r2, r1", "sub r0, r2, r1"));
  await expect(compare(dir, wrong)).rejects.toThrow("CatchupMod case 1 mismatch");
  const loop = await image7(armv7.replace("eor r0, r2, r3", "b ."));
  await expect(compare(dir, loop)).rejects.toThrow("did not return");
});

test("detects a wrong native function even when both original results agree", async () => {
  const wrong = await assemble("aarch64-linux-gnu", arm64.replace("eor w0", "orr w0"));
  await recompile(dir, codeImage(wrong, "arm64", 0));
  await Bun.write(join(dir, "arm64.bin"), image64);
  await expect(compare(dir, await image7())).rejects.toThrow("GetMatchTime case 3 mismatch");
});

test("rejects native writes even when the returned value is correct", async () => {
  const write = arm64.replace("eor w0", "str w9, [x0]\neor w0").replace(".rept 18", ".rept 17");
  const elf = await assemble("aarch64-linux-gnu", write);
  await recompile(dir, codeImage(elf, "arm64", 0));
  await Bun.write(join(dir, "arm64.bin"), image64);
  await expect(compare(dir, await image7())).rejects.toThrow("modified object");
});

test("compares the entire mutable object and the stored word across both calls", async () => {
  await recompile(dir, image64);
  const offByOne = await image7(armv7.replace("#0xff", "#0xfe"));
  await expect(compare(dir, offByOne)).rejects.toThrow("Pause case 0 mismatch");
  // The low word at +0xbc still matches, but a wider write clobbers its neighbour.
  const wide = await image7(armv7.replace("str r2,", "strd r2, r3,"));
  await expect(compare(dir, wide)).rejects.toThrow("unexpected write");
  const stale = await image7(armv7.replace("mvn r0, r2", "cmp r2, #255\nmvnne r0, r2\nmoveq r0, #0"));
  await expect(compare(dir, stale)).rejects.toThrow("Pause -> IsPaused mismatch for 00000000");
});
