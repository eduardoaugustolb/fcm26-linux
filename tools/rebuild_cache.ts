import { cp, mkdir, mkdtemp, rename, rm } from "node:fs/promises";
import { dirname, join } from "node:path";

export async function fingerprint(files: string[], values: unknown[] = []) {
  const key = new Bun.CryptoHasher("sha256").update(JSON.stringify(values));
  for (const path of files.toSorted()) {
    const hash = new Bun.CryptoHasher("sha256");
    for await (const chunk of Bun.file(path).stream()) hash.update(chunk);
    key.update(JSON.stringify([path, hash.digest("hex")]));
  }
  return key.digest("hex");
}

export async function writeJson(path: string, value: unknown) {
  const temporary = path + ".tmp";
  await Bun.write(temporary, JSON.stringify(value, null, 2) + "\n");
  await rename(temporary, path);
}

export async function readJson<T>(path: string): Promise<T | undefined> {
  const file = Bun.file(path);
  if (await file.exists()) return file.json();
}

async function scripts(project: string) {
  return Array.fromAsync(new Bun.Glob("Assets/**/*.cs").scan({ cwd: project }));
}

export async function saveStubs(project: string, stubs: string) {
  for (const name of await scripts(project)) await Bun.write(join(stubs, name), Bun.file(join(project, name)));
}

export async function syncScripts(
  project: string, stubs: string, workspace: string, run: string, key: string,
  apply: (project: string, run: string) => Promise<void>,
) {
  const manifest = join(workspace, "scripts.json");
  const previous = await readJson<{ key: string; owned: string[] }>(manifest);
  if (previous?.key === key) return 0;

  const scratch = await mkdtemp(join(run, "scripts-"));
  try {
    await cp(stubs, scratch, { recursive: true });
    await apply(scratch, run);
    const generated = await scripts(scratch);
    const owned = [];
    for (const name of generated) {
      if (!(await Bun.file(join(stubs, name)).exists())) owned.push(name);
    }
    // An interrupted sync must recover even when the next run requests the old patch set.
    await writeJson(manifest, { key: "", owned: [...new Set([...(previous?.owned ?? []), ...owned])] });
    let changed = 0;
    for (const name of generated) {
      const target = join(project, name);
      const file = Bun.file(target);
      const contents = Buffer.from(await Bun.file(join(scratch, name)).arrayBuffer());
      if (await file.exists() && contents.equals(Buffer.from(await file.arrayBuffer()))) continue;
      await Bun.write(target + ".tmp", contents);
      await rename(target + ".tmp", target);
      changed++;
    }
    for (const name of previous?.owned ?? []) {
      if (generated.includes(name)) continue;
      await rm(join(project, name), { force: true });
      await rm(join(project, name + ".meta"), { force: true });
      changed++;
    }
    await writeJson(manifest, { key, owned });
    return changed;
  } finally {
    await rm(scratch, { recursive: true, force: true });
  }
}

export async function lockRebuild(lock: string, args: string[]) {
  await mkdir(dirname(lock), { recursive: true });
  const worker = Bun.spawn(["flock", "-n", "-F", "-E", "75", lock, process.execPath, ...args], {
    env: { ...process.env, FCM26_REBUILD_LOCK: lock },
    stdout: "inherit", stderr: "inherit", stdin: "inherit",
  });
  const interrupt = () => worker.kill("SIGTERM");
  process.once("SIGTERM", interrupt);
  process.once("SIGINT", interrupt);
  try {
    const code = await worker.exited;
    if (code === 75) throw new Error("Workspace incremental ocupado por build ou smoke.");
    return code;
  } finally {
    process.off("SIGTERM", interrupt);
    process.off("SIGINT", interrupt);
  }
}
