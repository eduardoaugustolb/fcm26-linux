import { join } from "node:path";

export const revision = "4a2004953e396fca04e940c300cad7c9f5fa77f3";
const upstream = "https://raw.githubusercontent.com/sp00nznet/androidrecomp/" + revision;
const wheels = "https://files.pythonhosted.org/packages";
const cache = join(import.meta.dir, "../.tools/static-oracle");

// Keep the Python lifter and native headers private to this tool, even in CI.
const files = [
  ["lifter.py", "7b8fedb687d3947a9de7087ed70f570fb98dbfbeca1e885fcab46c3c381acf62",
    upstream + "/tools/lifter.py"],
  ["arm64_context.h", "4e7b3f0391df295d68dbf1a9f70046aaee97b96c5a344eba814a0931e433e7e6",
    upstream + "/runtime/arm64_context.h"],
  ["LICENSE", "b74f1450f6b98e06888f4ea0dd1710518ccb87c5b344a3e779e918c13773251e",
    upstream + "/LICENSE"],
  ["pyelftools.whl", "013df952a006db5e138b1edf6d8a68ecc50630adbd0d83a2d41e7f846163d738",
    wheels + "/af/43/700932c4f0638c3421177144a2e86448c0d75dbaee2c7936bda3f9fd0878/pyelftools-0.32-py3-none-any.whl"],
  ["capstone.whl", "273fd8d747d2e35c88f91450be51a603ecfaafb00d96d9f315dcb8689c86193e",
    wheels + "/d1/39/17747862222bb062e86b501f1f148d5ff589b77908b080d30f7f085cbfb7/capstone-5.0.9-py3-none-manylinux_2_17_x86_64.manylinux2014_x86_64.whl"],
  ["unicorn.whl", "9d6e6dea140560de4ebd8446661f7ef84a357d428c14a3ef09dacd306ec8c239",
    wheels + "/e7/df/ded5e3684c2d7600b30cc8a7530277b8cb36644a1a9d34cade7ebb45604c/unicorn-2.1.4-cp37-abi3-manylinux_2_17_x86_64.manylinux2014_x86_64.whl"],
];

export function run(cwd: string, ...cmd: string[]) {
  const result = Bun.spawnSync(cmd, { cwd, timeout: 60_000, env: { PATH: process.env.PATH, PYTHONPATH: "." } });
  if (result.exitCode !== 0)
    throw new Error(`${cmd[0]} (${result.signalCode ?? result.exitCode})\n${result.stderr}${result.stdout}`);
  return result.stdout.toString();
}

export async function prepare(dir?: string) {
  if (process.platform !== "linux" || process.arch !== "x64") throw new Error("Requer Linux x86-64.");
  for (const [name, sha, url] of files) {
    const local = Bun.file(join(cache, sha));
    let data: Uint8Array;
    if (await local.exists()) {
      data = await local.bytes();
    } else {
      if (dir) throw new Error("Execute bun tools/static_deps.ts antes do oráculo.");
      const response = await fetch(url, { signal: AbortSignal.timeout(60_000) });
      if (!response.ok) throw new Error(`${name}: HTTP ${response.status}`);
      data = await response.bytes();
    }
    if (Bun.SHA256.hash(data, "hex") !== sha) throw new Error(`SHA-256 inválido para ${name}`);
    if (dir) {
      await Bun.write(join(dir, name), data);
      if (name.endsWith(".whl")) run(dir, "unzip", "-q", name);
    } else if (!(await local.exists())) await Bun.write(local, data);
  }
}

if (import.meta.main) await prepare();
