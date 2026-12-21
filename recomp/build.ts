import { mkdir, mkdtemp, rename, rm } from "node:fs/promises";
import { basename, join } from "node:path";
import { compare } from "../oracle/compare";
import { prepare, revision, run } from "./toolchain";
import { builds } from "./target";
import { verifiedInput } from "./inputs";
import { inventory } from "./inventory";
import { recompile } from "./translate";

export function compileSmoke(dir: string, { methods, probe }: Awaited<ReturnType<typeof compare>>) {
  const symbols = methods.map(m => `-D${m.name}=${m.arm64.symbol}`);
  run(dir, "clang", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-I.", "-Igen",
    ...symbols, `-DBEFORE=${probe.before}U`, `-DCOUNTER=${probe.counter}U`, `-DAFTER=${probe.after}U`,
    join(import.meta.dir, "../native/smoke.c"), "-L.", "-lmatchengine", "-Wl,-rpath,$ORIGIN", "-o", "fcm26-smoke");
}

async function main() {
  const paths = Bun.argv.slice(2);
  if (!paths.length) paths.push(Bun.env.FCM26_ARMV7_SO ?? "", Bun.env.FCM26_ARM64_SO ?? "");
  if (paths.length !== 2 || !paths[0] || !paths[1])
    throw new Error("Uso: bun run build <XAPK ou .so ARMv7> <APK ou .so ARM64>");

  const root = join(import.meta.dir, "../build");
  await mkdir(root, { recursive: true });
  const dir = await mkdtemp(join(root, ".recomp-"));
  const out = join(dir, "result");
  try {
    const { image: armv7 } = await verifiedInput(paths[0], "armv7", dir);
    const { image: arm64, elf } = await verifiedInput(paths[1], "arm64", dir);
    const frames = inventory(elf);
    await prepare(dir);
    const translation = await recompile(dir, arm64);
    const verification = await compare(dir, armv7);
    const { methods, probe } = verification;
    compileSmoke(dir, verification);
    const cases = methods.reduce((n, r) => n + r.cases, 0);
    const sequences = methods.find(r => r.name === "Pause")!.cases;
    const library = "libmatchengine.so";
    const data = await Bun.file(join(dir, library)).bytes();
    const report = {
      game: "FCM26 1.1.7 (50)", inputs: builds, section: "il2cpp", frames,
      translator: { name: "AndroidRecomp", revision, ...translation },
      compiler: run(dir, "clang", "--version").split("\n")[0],
      target: { arch: "Linux x86-64", library, sha256: Bun.SHA256.hash(data, "hex"), compiled: methods.length },
      oracle: { name: "Unicorn 2.1.4", executed: methods.length, equivalent: methods.length,
        cases, reads: cases - sequences, sequences, skipped: 0, mismatches: 0 },
      smoke: { executable: "fcm26-smoke", ...probe },
      methods,
      limits: "Quatro rotinas com objetos sintéticos. A sequência Pause → IsPaused testa apenas o contador de pausa. Não cobre uma partida, Unity ou o boot.",
    };
    await mkdir(out, { mode: 0o700 });
    await rename(join(dir, library), join(out, library));
    await rename(join(dir, "fcm26-smoke"), join(out, "fcm26-smoke"));
    console.error(run(out, "./fcm26-smoke").trim());
    await rename(join(dir, "LICENSE"), join(out, "LICENSE.AndroidRecomp"));
    await Bun.write(join(out, "report.json"), JSON.stringify(report, null, 2) + "\n");

    // Only completed runs are visible under linux-x86_64-*.
    const target = join(root, "linux-x86_64-" + basename(dir).slice(-6));
    await rename(out, target);
    console.error(`${methods.length} rotinas, ${translation.instructions} instruções ARM64, ${cases} casos verificados.`);
    console.log(target);
  } finally {
    await rm(dir, { recursive: true, force: true });
  }
}

if (import.meta.main) await main().catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
