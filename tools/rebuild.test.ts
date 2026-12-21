import { afterAll, expect, test } from "bun:test";
import { chmod, cp, mkdir, mkdtemp, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

const rebuildTimeout = 30_000;
const root = await mkdtemp(join(tmpdir(), "fcm26-rebuild-test-"));
afterAll(() => rm(root, { recursive: true }));

const tools = join(root, "tools");
await mkdir(tools);
for (const file of ["rebuild.ts", "rebuild_cache.ts", "unity_log_check.py", "Fcm26LocalBuild.cs", "fix_scene_ref_cycles.py", "rebind_ugui_scripts.py", "apply_body_patches.py", "copy_datasets.py"]) {
  await cp(join(import.meta.dir, file), join(tools, file));
}
// Keep this contract test independent of the growing set of reconstructed game classes.
const patches = join(tools, "patches");
await mkdir(join(patches, "bodies"), { recursive: true });
await mkdir(join(patches, "SSCVIS"), { recursive: true });
await Bun.write(join(patches, "SSCVIS/Pitch.cs"), "namespace SSCVIS { public class Pitch { public const int Ok = 1; } }\n");
for (const file of ["Tweener.cs", "bodies/PanelManager.Awake.csbody",
                    "bodies/DataManager.Instance.get.csbody"]) {
  await cp(join(import.meta.dir, "patches", file), join(patches, file));
}

// Synthetic scene-reference cycle (mirrors tools/test_fix_scene_ref_cycles.py):
// an extracted asset points into the scene object 1002 owned by GameObject 1000.
const SCENE_GUID = "11111111111111111111111111111111";
const ASSET_GUID = "22222222222222222222222222222222";
const SCENE_YAML = `%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!1 &1000
GameObject:
  m_ObjectHideFlags: 0
  m_Component:
  - component: {fileID: 1001}
  - component: {fileID: 1002}
  m_Name: Label
--- !u!114 &1001
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: 11500000, guid: 44444444444444444444444444444444, type: 3}
  m_LocalizeTarget: {fileID: 11400000, guid: ${ASSET_GUID}, type: 2}
--- !u!114 &1002
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: 11500000, guid: 44444444444444444444444444444444, type: 3}
--- !u!114 &1003
MonoBehaviour:
  m_GameObject: {fileID: 1000}
  m_Script: {fileID: -765806418, guid: d3e719b59ab71ba3f6b398058c866280, type: 3}
  m_Name:
`;
const ASSET_YAML = `%YAML 1.1
%TAG !u! tag:unity3d.com,2011:
--- !u!114 &11400000
MonoBehaviour:
  m_ObjectHideFlags: 0
  m_CorrespondingSourceObject: {fileID: 0}
  m_PrefabInstance: {fileID: 0}
  m_PrefabAsset: {fileID: 0}
  m_GameObject: {fileID: 0}
  m_Enabled: 1
  m_EditorHideFlags: 0
  m_Script: {fileID: 11500000, guid: 33333333333333333333333333333333, type: 3}
  m_Name:
  m_EditorClassIdentifier:
  mTarget: {fileID: 1002, guid: ${SCENE_GUID}, type: 2}
`;
await Bun.write(join(root, "cycle-fixture.json"), JSON.stringify({
  sceneYaml: SCENE_YAML, assetYaml: ASSET_YAML, sceneGuid: SCENE_GUID, assetGuid: ASSET_GUID,
}));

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
        const fx = await Bun.file(import.meta.dir + "/cycle-fixture.json").json();
        await Bun.write(path + "/ExportedProject/Assets/Scenes/Main.unity", fx.sceneYaml);
        await Bun.write(path + "/ExportedProject/Assets/Scenes/Main.unity.meta", "guid: " + fx.sceneGuid + "\\n");
        await Bun.write(path + "/ExportedProject/Assets/MonoBehaviour/MonoBehaviour_1.asset", fx.assetYaml);
        await Bun.write(path + "/ExportedProject/Assets/MonoBehaviour/MonoBehaviour_1.asset.meta", "guid: " + fx.assetGuid + "\\n");
        await Bun.write(path + "/ExportedProject/Packages/manifest.json", "{\\"dependencies\\":{}}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Plugins/UnityEngine.UI.dll", "synthetic plugin");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/Tweener.cs", "// STUB_TWEENER\\npublic static class Tweener {}\\n");
        await mkdir(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/SSCVIS", { recursive: true });
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/SSCVIS/Pitch.cs", "namespace SSCVIS { public class Pitch {} }\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/PanelManager.cs",
          "public class PanelManager\\n{\\n\\tprivate void Awake()\\n\\t{\\n\\t}\\n}\\n");
        await Bun.write(path + "/ExportedProject/Assets/Scripts/Assembly-CSharp/DataManager.cs",
          "public class DataManager\\n{\\n\\tpublic static DataManager Instance\\n\\t{\\n\\t\\tget\\n\\t\\t{\\n\\t\\t\\treturn null;\\n\\t\\t}\\n\\t}\\n}\\n");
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
  const fail = (why) => { console.error("FAKEUNITY FAIL: " + why); process.exit(7); };
  const project = Bun.argv[Bun.argv.indexOf("-projectPath") + 1];
  const script = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/__JobReflectionRegistrationOutput__1.cs").text();
  if (script.includes("DOTSCompilerGenerated") || !(await Bun.file(project + "/Assets/Editor/Fcm26LocalBuild.cs").exists())) fail("dots/helper");
  const scene = await Bun.file(project + "/Assets/Scenes/Main.unity").text();
  if (await Bun.file(project + "/Assets/MonoBehaviour/MonoBehaviour_1.asset").exists() || scene.includes("22222222222222222222222222222222")) fail("cycle");
  const manifest = JSON.parse(await Bun.file(project + "/Packages/manifest.json").text());
  if (manifest.dependencies["com.unity.ugui"] !== "2.0.0" || await Bun.file(project + "/Assets/Plugins/UnityEngine.UI.dll").exists()) fail("manifest/dll");
  if (scene.includes("d3e719b59ab71ba3f6b398058c866280") || !scene.includes("fe87c0e1cc204ed48ad3b37840f39efc")) fail("rebind");
  const tweener = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/Tweener.cs").text();
  if (tweener.includes("STUB_TWEENER") || !tweener.includes("Sinusoidal_EaseInOut")) fail("tweener patch: " + tweener.slice(0, 80));
  const visPitch = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/SSCVIS/Pitch.cs").text();
  if (!visPitch.includes("Ok = 1")) fail("nested script patch");
  const pm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/PanelManager.cs").text();
  if (pm.includes("SetParentGroup") === Boolean(process.env.EXPECT_STUB)) fail("panelmanager awake patch");
  const dm = await Bun.file(project + "/Assets/Scripts/Assembly-CSharp/DataManager.cs").text();
  if (!dm.includes("return _instance;")) fail("datamanager accessor patch");
  if (process.env.FAIL_BUILD) process.exit(8);
  if (process.env.NO_RECEIPT) process.exit(0);
  const player = process.env.FCM26_LINUX_PLAYER;
  await Bun.write(player, "synthetic player");
  const output = player.slice(0, player.lastIndexOf("/"));
  await Bun.write(output + "/FCM26_Data/data", "synthetic data");
  await Bun.write(output + "/UnityPlayer.so", "synthetic library");
  Bun.spawnSync(["chmod", "+x", player]);
  await Bun.write(process.env.FCM26_BUILD_RECEIPT, "synthetic receipt");
  await Bun.write(Bun.argv[Bun.argv.indexOf("-logFile") + 1], "Exiting batchmode successfully now!");

}
`);
await chmod(ripper, 0o755);
await chmod(unity, 0o755);

function writePackage(path: string, missing = false, tag = "synthetic dataset") {
  const result = Bun.spawnSync(["python3", "-c", `
from io import BytesIO
from sys import argv
from zipfile import ZipFile
from pathlib import Path
path = Path(argv[1])
names = ["ClubsBinary.csd", "DataSet1/PlayerBinary.csd", "DataSet1/StaffBinary.csd",
         "DataSet2/PlayerBinary.csd", "DataSet2/StaffBinary.csd"]
payload = BytesIO() if path.suffix == ".xapk" else path
with ZipFile(payload, "w") as apk:
    for name in names[int(argv[2]):]:
        apk.writestr("assets/" + name, argv[3].encode())
if isinstance(payload, BytesIO):
    with ZipFile(path, "w") as xapk:
        xapk.writestr("dataset.apk", payload.getvalue())
`, path, missing ? "1" : "0", tag]);
  expect(result.exitCode, result.stderr.toString()).toBe(0);
}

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
  writePackage(xapk);
  writePackage(apk);

  const exported = await run(["--export-only", xapk]);
  expect(exported.code, exported.stderr).toBe(0);
  const project = exported.stdout.match(/^Projeto exportado: (.+)$/m)![1];
  expect(await Bun.file(join(project, "ProjectSettings/ProjectVersion.txt")).exists()).toBe(true);

  const built = await run([apk]);
  expect(built.code, built.stderr).toBe(0);
  expect(built.stdout).toContain("Ciclos de cena: 1 encontrados, 1 inlineados, 0 restantes.");
  expect(built.stdout).toContain("Scripts uGUI religados ao pacote: 1 referências.");
  expect(built.stdout).toContain("Patch de script aplicado: Tweener.cs");
  expect(built.stdout).toContain("Corpo de método aplicado: PanelManager.Awake");
  expect(built.stdout).toContain("Corpo de método aplicado: DataManager.Instance.get");
  expect(built.stdout).toContain("Datasets copiados para StreamingAssets: 5 arquivos.");
  const player = built.stdout.match(/^Player Linux: (.+)$/m)![1];
  expect(await Bun.file(player).text()).toBe("synthetic player");
  expect(player).not.toContain(project.split("/export/")[0]);
}, rebuildTimeout);

test("rejects invalid input and propagates a Unity build failure", async () => {
  expect((await run(["game.zip"])).code).toBe(1);
  const apk = join(root, "failure.apk");
  writePackage(apk);
  const failed = await run([apk], { FAIL_BUILD: "1" });
  expect(failed.code).toBe(1);
  expect(failed.stderr).toContain("Build Linux falhou (Unity: 8)");
}, rebuildTimeout);


test("rejects an incomplete APK and a corrupted package", async () => {
  const apk = join(root, "missing.apk");
  writePackage(apk, true);
  const missing = await run([apk]);
  expect(missing.code).toBe(1);
  expect(missing.stderr).toContain("datasets ausentes: assets/ClubsBinary.csd");
  await Bun.write(apk, "not a zip");
  const corrupted = await run([apk]);
  expect(corrupted.code).toBe(1);
  expect(corrupted.stderr).toContain("Cópia de datasets falhou");
}, rebuildTimeout);


test("reuses the Unity workspace, restores removed patches and rejects stale players", async () => {
  const apk = join(root, "incremental.apk");
  writePackage(apk);
  const args = ["--incremental", apk];
  const cold = await run(args);
  expect(cold.code, cold.stderr).toBe(0);
  const player = cold.stdout.match(/^Player Linux: (.+)$/m)![1];
  const workspace = join(player, "../..");
  const manifest = Bun.file(join(workspace, "latest.json"));

  const warm = await run(args);
  expect(warm.code, warm.stderr).toBe(0);
  expect(warm.stdout).toContain(`Player Linux: ${player}`);
  expect(warm.stdout).toContain("Scripts atualizados: 0");
  expect(warm.stdout).not.toContain("Ciclos de cena:");
  expect((await manifest.json()).run).not.toBe(cold.stdout.match(/^Execução local: (.+)$/m)![1]);

  const fragment = Bun.file(join(patches, "bodies/PanelManager.Awake.csbody"));
  const contents = await fragment.text();
  try {
    await fragment.delete();
    const restored = await run(args, { EXPECT_STUB: "1" });
    expect(restored.code, restored.stderr).toBe(0);
    expect(restored.stdout).toContain("Scripts atualizados: 1");
  } finally {
    await Bun.write(fragment, contents);
  }

  const guard = Bun.spawn(["flock", join(root, "unity-build/incremental.lock"),
    "sh", "-c", "printf locked; cat >/dev/null"], { stdin: "pipe", stdout: "pipe" });
  try {
    await guard.stdout.getReader().read();
    const concurrent = await run(args);
    expect(concurrent.code).toBe(1);
    expect(concurrent.stderr).toContain("Workspace incremental ocupado por build ou smoke.");
    expect(await manifest.exists()).toBe(true);
  } finally {
    guard.stdin.end();
    await guard.exited;
  }

  const stale = await run(args, { NO_RECEIPT: "1" });
  expect(stale.code).toBe(1);
  expect(stale.stderr).toContain("Build Linux falhou (Unity: 0)");
  expect(stale.stdout).not.toContain("Player Linux:");
  expect(await Bun.file(join(workspace, "latest.json")).exists()).toBe(false);
  expect(await Bun.file(player).exists()).toBe(true);

  writePackage(apk, false, "different input");
  const changedSource = await run(args);
  expect(changedSource.code, changedSource.stderr).toBe(0);
  expect(changedSource.stdout).toContain("Ciclos de cena: 1");
  expect(changedSource.stdout).not.toContain(`Player Linux: ${player}`);
}, rebuildTimeout);
