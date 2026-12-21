import { afterAll, expect, test } from "bun:test";
import { cp, mkdtemp, readdir, rm, truncate } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { readLibrary, verifiedInput } from "../recomp/inputs";

const dir = await mkdtemp(join(tmpdir(), "fcm26 packages "));
afterAll(() => rm(dir, { recursive: true, force: true }));

function zip(name: string, ...entries: string[]) {
  const r = Bun.spawnSync(["python3", "-IB", "-m", "zipfile", "-c", name, ...entries], { cwd: dir });
  expect(r.exitCode, r.stderr.toString()).toBe(0);
  return join(dir, name);
}

const lib = join(dir, "lib/armeabi-v7a/libil2cpp.so");
await Bun.write(lib, "synthetic armv7");
await Bun.write(join(dir, "lib/arm64-v8a/libil2cpp.so"), "synthetic arm64");
await Bun.write(join(dir, "unrelated"), "not an APK");
const split = "config.armeabi_v7a.apk";
const apk = zip(split, "lib");
const xapk = zip("game with spaces.xapk", "unrelated", split);

test("reads only the selected ABI and validates the nested library hash", async () => {
  const temp = await mkdtemp(join(dir, "isolated-"));
  expect(await readLibrary(xapk, "armv7", temp)).toEqual(Buffer.from("synthetic armv7"));
  expect(await readLibrary(apk, "arm64", temp)).toEqual(Buffer.from("synthetic arm64"));
  expect(await readLibrary(lib, "armv7", temp)).toEqual(Buffer.from("synthetic armv7"));
  expect(await readdir(temp)).toEqual(["armv7.apk"]);
  await expect(verifiedInput(xapk, "armv7", temp)).rejects.toThrow("SHA-256");
});

test("missing, duplicated and malformed splits cannot fall back to another ABI", async () => {
  await expect(readLibrary(xapk, "arm64", dir)).rejects.toThrow("config.arm64_v8a.apk");
  const duplicate = zip("duplicate.xapk", split, split);
  await expect(readLibrary(duplicate, "armv7", dir)).rejects.toThrow("ambígua");
  const broken = join(dir, "broken.apk");
  await Bun.write(broken, "invalid");
  await expect(readLibrary(broken, "arm64", dir)).rejects.toThrow("lib/arm64-v8a/");
});

test("rejects an oversized input before hashing", async () => {
  const big = join(dir, "too-big.so");
  await Bun.write(big, "sparse");
  await truncate(big, 80 * 1024 * 1024 + 1);
  await expect(readLibrary(big, "arm64", dir)).rejects.toThrow("80 MiB");
});

test("CLI failure cleans its own scratch directory and preserves previous outputs", async () => {
  const root = join(import.meta.dir, "..");
  for (const folder of ["recomp", "oracle"])
    await cp(join(root, folder), join(dir, folder), { recursive: true });
  await Bun.write(join(dir, "build/previous"), "keep");
  const result = Bun.spawnSync([process.execPath, "recomp/build.ts", xapk, apk], { cwd: dir });
  expect(result.exitCode).toBe(1);
  expect(result.stderr.toString()).toContain("SHA-256");
  expect(await readdir(join(dir, "build"))).toEqual(["previous"]);
  expect(await Bun.file(join(dir, "build/previous")).text()).toBe("keep");
});
