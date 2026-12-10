import { afterAll, expect, test } from "bun:test";
import { chmod, cp, mkdir, mkdtemp, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

const root = await mkdtemp(join(tmpdir(), "fcm26-rebuild-test-"));
afterAll(() => rm(root, { recursive: true }));

const tools = join(root, "tools");
await mkdir(tools);
for (const file of ["rebuild.ts", "Fcm26LocalBuild.cs"]) {
  await cp(join(import.meta.dir, file), join(tools, file));
}

const ripper = join(root, "fake-ripper");
await Bun.write(ripper, `#!/usr/bin/env bun
import { mkdir } from "node:fs/promises";
let loaded = false;
const server = Bun.serve({
  hostname: "127.0.0.1",
  port: 0,
  async fetch(request) {
    const path = (await request.formData()).get("Path");
    switch (new URL(request.url).pathname) {
      case "/LoadFile":
        loaded = /\\.(apk|xapk)$/.test(path) && await Bun.file(path).exists();
        return new Response(null, { status: loaded ? 302 : 400 });
      case "/Export/UnityProject":
        if (!loaded) return new Response(null, { status: 400 });
        await mkdir(path + "/ExportedProject/ProjectSettings", { recursive: true });
        await Bun.write(path + "/ExportedProject/ProjectSettings/ProjectVersion.txt", "m_EditorVersion: 6000.0.63f1\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/__JobReflectionRegistrationOutput__1.cs", "[Unity.Jobs.DOTSCompilerGenerated]\\nclass Registration {}\\n");
        return new Response(null, { status: 302 });
      default:
        return new Response(null, { status: 404 });
    }
  },
});
console.log("Now listening on: " + server.url);
`);
const unity = join(root, "fake-unity");
await Bun.write(unity, `#!/usr/bin/env bun
if (Bun.argv.includes("-version")) {
  console.log("6000.0.63f1");
} else {
  const project = Bun.argv[Bun.argv.indexOf("-projectPath") + 1];
  const script = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/__JobReflectionRegistrationOutput__1.cs").text();
  if (script.includes("DOTSCompilerGenerated") || !(await Bun.file(project + "/Assets/Editor/Fcm26LocalBuild.cs").exists())) process.exit(7);
  if (process.env.FAIL_BUILD) process.exit(8);
  await Bun.write(process.env.FCM26_LINUX_PLAYER, "synthetic player");
}
`);
await chmod(ripper, 0o755);
await chmod(unity, 0o755);

async function run(args: string[], env: Record<string, string> = {}) {
  const process = Bun.spawn([Bun.which("bun")!, join(tools, "rebuild.ts"), ...args], {
    env: { ...Bun.env, ASSETRIPPER: ripper, UNITY: unity, ...env },
    stdout: "pipe", stderr: "pipe",
  });
  const [code, stdout, stderr] = await Promise.all([
    process.exited, new Response(process.stdout).text(), new Response(process.stderr).text(),
  ]);
  return { code, stdout, stderr };
}

test("exports an XAPK and builds an APK in separate runs", async () => {
  const xapk = join(root, "com jogo.xapk");
  const apk = join(root, "com jogo.apk");
  await Bun.write(xapk, "synthetic");
  await Bun.write(apk, "synthetic");

  const exported = await run(["--export-only", xapk]);
  expect(exported.code).toBe(0);
  const project = exported.stdout.match(/^Projeto exportado: (.+)$/m)![1];
  expect(await Bun.file(join(project, "ProjectSettings/ProjectVersion.txt")).exists()).toBe(true);

  const built = await run([apk]);
  expect(built.code).toBe(0);
  const player = built.stdout.match(/^Player Linux: (.+)$/m)![1];
  expect(await Bun.file(player).text()).toBe("synthetic player");
  expect(player).not.toContain(project.split("/export/")[0]);
});

test("rejects invalid input and propagates a Unity build failure", async () => {
  expect((await run(["game.zip"])).code).toBe(1);
  const apk = join(root, "failure.apk");
  await Bun.write(apk, "synthetic");
  const failed = await run([apk], { FAIL_BUILD: "1" });
  expect(failed.code).toBe(1);
  expect(failed.stderr).toContain("Build Linux falhou (Unity: 8)");
});
