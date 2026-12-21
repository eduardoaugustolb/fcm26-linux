import { join } from "node:path";
import { run } from "./static_deps";

export const builds = {
  armv7: {
    sha256: "e9bfbf43f857f7259ee29f200216074ff8b6236ca13d98e593f2ccb42d4ebbb8", image: 0xed1000,
    sliceHash: "518d3732ee82c77a2a456422aa698d65b488e842f4f965b340b17fa668ec3734",
  },
  arm64: {
    sha256: "3a601ae11e68437054730838ec62e14bc067566186dd3cb2114ce49dc822599a", image: 0x1e7a000,
    sliceHash: "f4d58a73818df00f4f72ff3fda1539327810d2ccb020cb22272ab19df70a3dd7",
  },
};
type Arch = keyof typeof builds;

// Offsets within the two code images. CatchupMod on ARMv7 includes its PC-relative literal.
export const routines = [
  { name: "Pause", armv7: [0x2a0, 16], arm64: [0x834, 16], cases: 65536 },
  { name: "GetMatchTime", armv7: [0xb848, 84], arm64: [0x62f4, 88], cases: 131072 },
  { name: "CatchupMod", armv7: [0xb918, 120], arm64: [0x63c8, 68], cases: 131072 },
  { name: "IsPaused", armv7: [0xb990, 20], arm64: [0x640c, 16], cases: 65536 },
] as const;

export async function verifiedInput(path: string, arch: Arch) {
  const data = Buffer.from(await Bun.file(path).arrayBuffer());
  if (Bun.SHA256.hash(data, "hex") !== builds[arch].sha256)
    throw new Error(`SHA-256 inesperado para ${arch} do FCM26 1.1.7 (50)`);
  const image = codeImage(data, arch);
  const hash = new Bun.CryptoHasher("sha256");
  for (const routine of routines) {
    const [offset, size] = routine[arch];
    hash.update(image.subarray(offset, offset + size));
  }
  if (hash.digest("hex") !== builds[arch].sliceHash) throw new Error(`Intervalos incorretos em ${arch}`);
  return image;
}

// Read both the section table and the code from the exact buffer we hashed.
function executable(elf: Buffer, arch: Arch, name: string) {
  const wide = arch === "arm64";
  if (elf.toString("hex", 0, 4) !== "7f454c46" || elf[4] !== (wide ? 2 : 1) ||
      elf[5] !== 1 || elf.readUInt16LE(18) !== (wide ? 183 : 40))
    throw new Error(`ELF inválido para ${arch}`);

  const word = (i: number) => wide ? Number(elf.readBigUInt64LE(i)) : elf.readUInt32LE(i);
  const table = word(wide ? 40 : 32);
  const stride = elf.readUInt16LE(wide ? 58 : 46);
  const count = elf.readUInt16LE(wide ? 60 : 48);
  const strings = elf.readUInt16LE(wide ? 62 : 50);
  if (stride !== (wide ? 64 : 40) || strings >= count || table + stride * count > elf.length)
    throw new Error("Tabela de seções ELF inválida");
  const names = word(table + strings * stride + (wide ? 24 : 16));
  const matches = [];
  for (let i = 0; i < count; i++) {
    const entry = table + stride * i;
    const start = names + elf.readUInt32LE(entry);
    if (elf.toString("latin1", start, start + name.length + 1) !== name + "\0") continue;
    const addr = word(entry + (wide ? 16 : 12));
    const offset = word(entry + (wide ? 24 : 16));
    const size = word(entry + (wide ? 32 : 20));
    // SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR
    if (elf.readUInt32LE(entry + 4) !== 1 || (word(entry + 8) & 6) !== 6 || offset + size > elf.length)
      throw new Error(`Seção ${name} inválida ou não executável`);
    matches.push({ addr, data: elf.subarray(offset, offset + size) });
  }
  if (matches.length !== 1) throw new Error(`Seção ${name} ausente ou ambígua`);
  return matches[0];
}

export function codeImage(elf: Buffer, arch: Arch, base = builds[arch].image) {
  const section = executable(elf, arch, "il2cpp");
  const image = Buffer.alloc(65536);
  for (const routine of routines) {
    const [offset, size] = routine[arch];
    const start = base + offset - section.addr;
    if (start < 0 || start + size > section.data.length || offset + size > image.length)
      throw new Error(`${routine.name} fora da seção il2cpp (${arch})`);
    section.data.copy(image, offset, start, start + size);
  }
  return image;
}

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
