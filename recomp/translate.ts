import { join } from "node:path";
import { run } from "./toolchain";
import { executable } from "./inputs";
import { routines } from "./target";

export async function recompile(dir: string, image: Buffer) {
  // AndroidRecomp scans .text/.plt. Describe just these leaves with STT_FUNC
  // symbols in a temporary ELF, preserving their positions relative to each other.
  await Bun.write(join(dir, "arm64.bin"), image);
  const assembly = routines.map(({ name, arm64: [offset, size] }) =>
    `.org ${offset}\n.type ${name},%function\n${name}:\n.incbin "arm64.bin",${offset},${size}\n.size ${name},${size}`);
  await Bun.write(join(dir, "sample.s"), [".text", ...assembly, ""].join("\n"));
  run(dir, "clang", "--target=aarch64-linux-gnu", "-c", "sample.s", "-o", "sample.o");
  const sample = Buffer.from(await Bun.file(join(dir, "sample.o")).arrayBuffer());
  const text = executable(sample, "arm64", ".text");
  const expected = routines.flatMap(({ arm64: [offset, size] }) => {
    if (!image.subarray(offset, offset + size).equals(text.data.subarray(offset, offset + size)))
      throw new Error("Bytes ARM64 alterados antes da tradução");
    return Array.from({ length: size / 4 }, (_, i) => offset + 4 * i);
  });

  run(dir, "python3", "-BS", "lifter.py", "sample.o", "--out", "gen", "--shards", "1",
    "--limit", String(routines.length), "--pc-notes");
  const generated = await Bun.file(join(dir, "gen/lifted_000.c")).text();
  const pcs = [...generated.matchAll(/\(c\)->pc = arc_image_bases\[0\] \+ UINT64_C\((\d+)\)/g)];
  const stubs = await Bun.file(join(dir, "gen/stubs.c")).text();
  if (stubs.includes("arc_trap") || pcs.length !== expected.length || pcs.some((m, i) => +m[1] !== expected[i]))
    throw new Error(`Tradução ARM64 incompleta ou com stubs (${pcs.length}/${expected.length})`);

  await Bun.write(join(dir, "base.c"), '#include "lifted.h"\nuint64_t arc_image_bases[1];\n');
  run(dir, "clang", "-std=gnu11", "-O2", "-I.", "-Igen", "-fPIC", "-shared", "-Wl,-z,defs",
    "gen/lifted_000.c", "base.c", "-lm", "-o", "libmatchengine.so");
  return { instructions: pcs.length, translated: routines.length };
}
