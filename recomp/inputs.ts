import { join, resolve } from "node:path";
import { type Arch, builds, routines } from "./target";

const maxBytes = 80 * 1024 * 1024;

function member(path: string, entry: string) {
  const read = (mode: string, maxBuffer: number) => Bun.spawnSync(["unzip", mode, path, entry], {
    env: { PATH: process.env.PATH }, timeout: 30_000, maxBuffer,
  });
  const listing = read("-Z1", 4096);
  if (!listing.success || listing.stdout.toString() !== entry + "\n")
    throw new Error(`Entrada ausente ou ambígua no pacote: ${entry}`);
  // Stream only a fixed member to stdout. Never extract paths from the archive.
  const data = read("-p", maxBytes);
  if (!data.success || !data.stdout.length || data.stdout.length > maxBytes)
    throw new Error(`Entrada inválida ou maior que 80 MiB: ${entry}`);
  return data.stdout;
}

export async function readLibrary(path: string, arch: Arch, dir: string) {
  const abi = arch === "armv7" ? "armeabi-v7a" : "arm64-v8a";
  const entry = `lib/${abi}/libil2cpp.so`;
  if (/\.xapk$/i.test(path)) {
    const split = member(resolve(path), "config." + abi.replace("-", "_") + ".apk");
    const temp = join(dir, arch + ".apk");
    await Bun.write(temp, split);
    return member(resolve(temp), entry);
  }
  if (/\.apk$/i.test(path)) return member(resolve(path), entry);
  const file = Bun.file(path);
  if (file.size > maxBytes) throw new Error("Biblioteca maior que 80 MiB");
  return Buffer.from(await file.arrayBuffer());
}

export async function verifiedInput(path: string, arch: Arch, dir: string) {
  const data = await readLibrary(path, arch, dir);
  if (Bun.SHA256.hash(data, "hex") !== builds[arch].sha256)
    throw new Error(`SHA-256 inesperado para ${arch} do FCM26 1.1.7 (50)`);
  const image = codeImage(data, arch);
  const hash = new Bun.CryptoHasher("sha256");
  for (const routine of routines) {
    const [offset, size] = routine[arch];
    hash.update(image.subarray(offset, offset + size));
  }
  if (hash.digest("hex") !== builds[arch].sliceHash) throw new Error(`Intervalos incorretos em ${arch}`);
  return { image, elf: data };
}

// Read both the section table and the code from the exact buffer we hashed.
export function section(elf: Buffer, arch: Arch, name: string, code = true) {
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
    if (elf.readUInt32LE(entry + 4) !== 1 || (word(entry + 8) & 6) !== (code ? 6 : 2) || offset + size > elf.length)
      throw new Error(`Seção ${name} inválida ou não executável`);
    matches.push({ addr, offset, data: elf.subarray(offset, offset + size) });
  }
  if (matches.length !== 1) throw new Error(`Seção ${name} ausente ou ambígua`);
  return matches[0];
}

export function codeImage(elf: Buffer, arch: Arch, base = builds[arch].image) {
  const code = section(elf, arch, "il2cpp");
  const image = Buffer.alloc(65536);
  for (const routine of routines) {
    const [offset, size] = routine[arch];
    const start = base + offset - code.addr;
    if (start < 0 || start + size > code.data.length || offset + size > image.length)
      throw new Error(`${routine.name} fora da seção il2cpp (${arch})`);
    code.data.copy(image, offset, start, start + size);
  }
  return image;
}
