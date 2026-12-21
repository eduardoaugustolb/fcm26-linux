import { expect, test } from "bun:test";
import { measure } from "../recomp/inventory";

// Tiny ELF64 with one executable segment. File offsets differ from virtual addresses.
function fixture() {
  const elf = Buffer.alloc(1024);
  const base = 0x4000;
  elf.write("7f454c46020101", "hex");
  elf.writeUInt16LE(183, 18);
  elf.writeBigUInt64LE(64n, 32);
  elf.writeBigUInt64LE(128n, 40);
  elf.writeUInt16LE(56, 54);
  elf.writeUInt16LE(1, 56);
  elf.writeUInt16LE(64, 58);
  elf.writeUInt16LE(5, 60);
  elf.writeUInt16LE(1, 62);
  elf.writeUInt32LE(1, 64);
  elf.writeUInt32LE(5, 68);
  elf.writeBigUInt64LE(BigInt(base), 80);
  elf.writeBigUInt64LE(1024n, 96);
  elf.writeBigUInt64LE(1024n, 104);
  const names = "\0.shstrtab\0.text\0il2cpp\0.eh_frame\0";
  elf.write(names, 448);
  function section(index: number, name: string, offset: number, size: number, flags: number) {
    const p = 128 + 64 * index;
    elf.writeUInt32LE(names.indexOf(name), p);
    elf.writeUInt32LE(index === 1 ? 3 : 1, p + 4);
    elf.writeBigUInt64LE(BigInt(flags), p + 8);
    elf.writeBigUInt64LE(BigInt(base + offset), p + 16);
    elf.writeBigUInt64LE(BigInt(offset), p + 24);
    elf.writeBigUInt64LE(BigInt(size), p + 32);
  }
  section(1, ".shstrtab", 448, names.length, 0);
  section(2, ".text", 512, 16, 6);
  section(3, "il2cpp", 528, 32, 6);
  section(4, ".eh_frame", 640, 72, 2);
  elf.write("1000000000000000017a5200017c1e011b0c1f00", 640, "hex");
  function frame(p: number, start: number, size: number) {
    elf.writeUInt32LE(12, p);
    elf.writeUInt32LE(p + 4 - 640, p + 4);
    elf.writeInt32LE(start - p - 8, p + 8);
    elf.writeUInt32LE(size, p + 12);
  }
  frame(660, 528, 16);
  frame(676, 512, 0);
  frame(692, 512, 12);
  return elf;
}

const selected = [[0x4210, 16]] as const;
test("orders FDEs by RVA, counts gaps and keeps the nonempty record at a repeated start", () => {
  const report = measure(fixture(), selected);
  expect(report.ranges).toBe(2);
  expect(report.empty).toBe(1);
  expect(report.sections.map(s => [s.name, s.ranges, s.bytesWithoutFde])).toEqual([
    [".text", 1, 4], ["il2cpp", 1, 16],
  ]);
  const pairs = Buffer.from("004200000c0000001042000010000000", "hex");
  expect(report.sha256).toBe(Bun.SHA256.hash(pairs, "hex"));
});

test("a selection must be unique and exactly span an il2cpp frame", () => {
  expect(() => measure(fixture(), [[0x4210, 12]])).toThrow("Limites");
  expect(() => measure(fixture(), [[0x4200, 12]])).toThrow("Limites");
  expect(() => measure(fixture(), [...selected, ...selected])).toThrow("duplicada");
});

test("rejects invalid records, mappings and overlapping ranges", () => {
  for (const [pos, value, message] of [
    [68, 4, "PT_LOAD"], [80, 0x5000, "PT_LOAD"], [96, 534, "PT_LOAD"],
    [660, 80, "truncado"], [664, 6, "sem CIE"], [656, 0, "CIE desconhecida"],
    [688, 8, "sobreposta"], [672, 40, "fora da seção"], [672, 15, "desalinhada"],
  ] as const) {
    const elf = fixture();
    elf.writeUInt32LE(value, pos);
    expect(() => measure(elf, selected)).toThrow(message);
  }
});
