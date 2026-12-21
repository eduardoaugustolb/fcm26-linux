import { mkdir, mkdtemp, rename, rm } from "node:fs/promises";
import { join } from "node:path";
import { writeJson } from "./rebuild_cache";
import { prepare, revision, run } from "../recomp/toolchain";
import { builds, recompile, routines, verifiedInput } from "../recomp/translate";

export async function compare(dir: string, armv7: Buffer) {
  await Bun.write(join(dir, "armv7.bin"), armv7);
  const entries = routines.map(({ name, armv7: [a], arm64: [b, size] }) =>
    `[${name}] = { .name="${name}", .armv7=${a}, .arm64=${b}, .size64=${size}, .native=fn0_${b.toString(16)} },`);
  await Bun.write(join(dir, "routines.inc"), entries.join("\n") + "\n");
  run(dir, "clang", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-I.", "-Igen",
    "-Iunicorn/include", join(import.meta.dir, "../oracle/matchengine.c"), "-L.", "-Lunicorn/lib",
    "-lmatchengine", "-l:libunicorn.so.2", "-Wl,-rpath,$ORIGIN:$ORIGIN/unicorn/lib", "-o", "check");
  const lines = run(dir, "./check").trim().split("\n");
  if (lines.length !== routines.length) throw new Error("Contagem de rotinas incorreta");
  return routines.map((r, i) => {
    const [name, count] = lines[i].split(" ");
    const cases = Number(count);
    if (name !== r.name || cases !== r.cases) throw new Error(`Contagem incorreta para ${r.name}: ${lines[i]}`);
    return {
      name, armv7: { rva: builds.armv7.image + r.armv7[0], bytes: r.armv7[1] },
      arm64: { rva: builds.arm64.image + r.arm64[0], bytes: r.arm64[1], symbol: `fn0_${r.arm64[0].toString(16)}` },
      check: name === "Pause" ? "Pause → IsPaused (4096 bytes)" : "return",
      cases, skipped: r.cases - cases, mismatches: 0,
    };
  });
}

async function main() {
  if (Bun.argv.length !== 4)
    throw new Error("Uso: bun tools/static_oracle.ts <libil2cpp-armv7.so> <libil2cpp-arm64.so>");
  const armv7 = await verifiedInput(Bun.argv[2], "armv7");
  const arm64 = await verifiedInput(Bun.argv[3], "arm64");
  const root = join(import.meta.dir, "../.quality");
  await mkdir(root, { recursive: true });
  const out = await mkdtemp(join(root, "static-oracle-"));
  const dir = join(out, "work");
  try {
    await prepare(dir);
    const translation = await recompile(dir, arm64);
    const methods = await compare(dir, armv7);
    const cases = methods.reduce((n, r) => n + r.cases, 0);
    const sequences = methods.find(r => r.name === "Pause")!.cases;
    const library = "libmatchengine.so";
    const data = await Bun.file(join(dir, library)).bytes();
    const report = {
      game: "FCM26 1.1.7 (50)", inputs: builds, section: "il2cpp",
      translator: { name: "AndroidRecomp", revision, ...translation },
      compiler: run(dir, "clang", "--version").split("\n")[0],
      target: { arch: "Linux x86-64", library, sha256: Bun.SHA256.hash(data, "hex"), compiled: methods.length },
      oracle: { name: "Unicorn 2.1.4", executed: methods.length, equivalent: methods.length,
        cases, reads: cases - sequences, sequences, skipped: 0, mismatches: 0 },
      methods,
      limits: "Quatro rotinas com objetos sintéticos. A sequência Pause → IsPaused testa apenas o contador de pausa. Não cobre uma partida, Unity ou o boot.",
    };
    await rename(join(dir, library), join(out, library));
    await writeJson(join(out, "report.json"), report);
    console.log(JSON.stringify(report, null, 2));
    console.log("Relatório e biblioteca:", out);
  } catch (error) {
    await rm(out, { recursive: true, force: true });
    throw error;
  } finally {
    await rm(dir, { recursive: true, force: true });
  }
}

if (import.meta.main) await main().catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
