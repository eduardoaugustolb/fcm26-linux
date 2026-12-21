import { section } from "./inputs";
import { builds, routines } from "./target";

// Independent llvm-dwarfdump reference, ordered by start address (see STATIC_RECOMP.md).
const expected = "31478da55397505ed0a2f3ddd369be223ff6ee380d3fb4851d956cc67a8d48fe";

function codeSection(elf: Buffer, name: string) {
  const { addr, offset, data } = section(elf, "arm64", name);
  const start = Number(elf.readBigUInt64LE(32));
  const count = elf.readUInt16LE(56);
  if (elf.readUInt16LE(54) !== 56 || start + 56 * count > elf.length)
    throw new Error("Tabela de segmentos inválida");
  for (let p = start; p < start + 56 * count; p += 56) {
    if (elf.readUInt32LE(p) !== 1 || !(elf.readUInt32LE(p + 4) & 1)) continue;
    const delta = offset - Number(elf.readBigUInt64LE(p + 8));
    if (delta >= 0 && delta === addr - Number(elf.readBigUInt64LE(p + 16)) &&
        delta + data.length <= Number(elf.readBigUInt64LE(p + 32)) &&
        delta + data.length <= Number(elf.readBigUInt64LE(p + 40)))
      return { name, addr, bytes: data.length, ranges: 0, bytesWithoutFde: data.length };
  }
  throw new Error(`${name} fora de PT_LOAD executável`);
}

// FCM26 1.1.7 uses two CIE layouts, both with signed 32-bit PC-relative FDEs.
// .eh_frame_hdr drops a nonempty record sharing its start with a zero-length FDE.
function frames(elf: Buffer) {
  const { addr, data } = section(elf, "arm64", ".eh_frame", false);
  const cies = new Set<number>();
  const ranges: { start: number; size: number }[] = [];
  let empty = 0;
  for (let p = 0; p < data.length;) {
    const length = data.readUInt32LE(p);
    if (!length && p + 4 === data.length) break;
    if (length < 12 || p + 4 + length > data.length) throw new Error("Registro .eh_frame truncado");
    const back = data.readUInt32LE(p + 4);
    if (!back) {
      const known = (length === 16 && data.toString("latin1", p + 9, p + 12) === "zR\0") ||
        (length === 28 && data.toString("latin1", p + 9, p + 14) === "zPLR\0");
      if (!known || data[p + 8] !== 1 || data[p + length] !== 0x1b) throw new Error("CIE desconhecida");
      cies.add(p);
    } else {
      if (!cies.has(p + 4 - back)) throw new Error("FDE sem CIE correspondente");
      const start = addr + p + 8 + data.readInt32LE(p + 8);
      const size = data.readUInt32LE(p + 12);
      if (size) ranges.push({ start, size });
      else empty++;
    }
    p += 4 + length;
  }
  return { ranges: ranges.sort((a, b) => a.start - b.start), empty };
}

export function measure(elf: Buffer, selected: readonly (readonly [number, number])[]) {
  const text = codeSection(elf, ".text");
  const il2cpp = codeSection(elf, "il2cpp");
  const { ranges, empty } = frames(elf);
  const remaining = new Map(selected);
  if (remaining.size !== selected.length) throw new Error("Rotina duplicada");
  const pairs = Buffer.alloc(ranges.length * 8);
  let end = 0;
  for (const [i, { start, size }] of ranges.entries()) {
    if (start < end || start % 4 || size % 4) throw new Error("FDE sobreposta ou desalinhada");
    end = start + size;
    const code = start >= il2cpp.addr ? il2cpp : text;
    if (start < code.addr || end > code.addr + code.bytes) throw new Error("FDE fora da seção de código");
    code.ranges++;
    code.bytesWithoutFde -= size;
    if (code === il2cpp && remaining.get(start) === size) remaining.delete(start);
    pairs.writeUInt32LE(start, 8 * i);
    pairs.writeUInt32LE(size, 8 * i + 4);
  }
  if (remaining.size)
    throw new Error("Limites das rotinas não coincidem com os FDEs de il2cpp");
  return { sections: [text, il2cpp], ranges: ranges.length, empty, selected: selected.length,
    sha256: Bun.SHA256.hash(pairs, "hex") };
}

export function inventory(elf: Buffer) {
  const report = measure(elf, routines.map(({ arm64: [offset, size] }) => [builds.arm64.image + offset, size]));
  if (report.sha256 !== expected) throw new Error("Inventário ARM64 divergente da referência LLVM");
  return report;
}
