import { join } from "node:path";
import { run } from "../recomp/toolchain";
import { builds, routines } from "../recomp/translate";

export async function compare(dir: string, armv7: Buffer) {
  await Bun.write(join(dir, "armv7.bin"), armv7);
  const entries = routines.map(({ name, armv7: [a], arm64: [b, size] }) =>
    `[${name}] = { .name="${name}", .armv7=${a}, .arm64=${b}, .size64=${size}, .native=fn0_${b.toString(16)} },`);
  await Bun.write(join(dir, "routines.inc"), entries.join("\n") + "\n");
  run(dir, "clang", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-I.", "-Igen",
    "-Iunicorn/include", join(import.meta.dir, "matchengine.c"), "-L.", "-Lunicorn/lib",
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
