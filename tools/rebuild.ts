import { access, copyFile, mkdir, mkdtemp, realpath, stat } from "node:fs/promises";
import { constants } from "node:fs";
import { dirname, extname, isAbsolute, join, resolve } from "node:path";

const root = resolve(import.meta.dir, "..");
const version = "6000.0.63f1";
const usage = "Uso: bun tools/rebuild.ts [--export-only] <jogo.xapk|jogo.apk>";

async function exportProject(input: string, run: string) {
  const ripper = resolve(process.env.ASSETRIPPER ?? join(root, ".tools/assetripper/AssetRipper.GUI.Free"));
  const log = join(run, "assetripper.log");
  await access(ripper, constants.X_OK);

  const server = Bun.spawn(
    [ripper, "--headless", "--port", "0", "--log-path", log],
    { cwd: run, stdout: "pipe", stderr: "inherit" },
  );
  const ready = Promise.withResolvers<string>();
  let output = "";
  const drain = (async () => {
    for await (const chunk of server.stdout.pipeThrough(new TextDecoderStream())) {
      output = (output + chunk).slice(-4096);
      const url = output.match(/Now listening on: (http:\/\/127\.0\.0\.1:\d+)/)?.[1];
      if (url) ready.resolve(url);
    }
    ready.reject(new Error(`AssetRipper encerrou antes de responder. Log: ${log}`));
  })();
  const startupTimeout = setTimeout(
    () => ready.reject(new Error(`AssetRipper não iniciou. Log: ${log}`)), 30_000,
  );

  try {
    const url = await ready.promise;
    const post = async (route: string, path: string) => {
      const response = await fetch(url + route, {
        method: "POST",
        body: new URLSearchParams({ Path: path }),
        redirect: "manual",
      });
      if (!response.ok && response.status !== 302 && response.status !== 303) {
        throw new Error(`AssetRipper ${route}: HTTP ${response.status}. Log: ${log}`);
      }
      await response.body?.cancel();
    };
    await post("/LoadFile", input);
    const destination = join(run, "export");
    await post("/Export/UnityProject", destination);
    const project = join(destination, "ExportedProject");
    const projectVersion = Bun.file(join(project, "ProjectSettings/ProjectVersion.txt"));
    if (!(await projectVersion.exists()) ||
        !(await projectVersion.text()).split(/\r?\n/).includes(`m_EditorVersion: ${version}`)) {
      throw new Error(`Exportação incompleta ou versão diferente de ${version}. Log: ${log}`);
    }
    return project;
  } finally {
    clearTimeout(startupTimeout);
    server.kill();
    await Promise.all([server.exited, drain]);
  }
}

// AssetRipper may export assets pointing into scenes, which Unity rejects with
// repeated ReadObjectThreaded errors. Re-inline those components before import.
async function repairSceneCycles(project: string, run: string) {
  const python = Bun.which("python3");
  if (!python) throw new Error("python3 é necessário para o reparo de ciclos de cena.");
  const script = join(import.meta.dir, "fix_scene_ref_cycles.py");
  const report = join(run, "scene-cycles.json");

  const apply = Bun.spawnSync([python, script, project, "--apply", "--json-out", report],
    { stdout: "inherit", stderr: "inherit" });
  if (apply.exitCode !== 0) {
    throw new Error(`Reparo de ciclos de cena falhou (exit ${apply.exitCode}). Relatório: ${report}`);
  }
  const verifyRun = Bun.spawnSync([python, script, project, "--verify"],
    { stdout: "inherit", stderr: "inherit" });
  if (verifyRun.exitCode !== 0) {
    throw new Error(`Ciclos de referência de cena restantes após o reparo. Relatório: ${report}`);
  }
  const parsed = JSON.parse(await Bun.file(report).text()) as
    { cycles_found: number; assets_inlined: number };
  console.log(
    `Ciclos de cena: ${parsed.cycles_found} encontrados, ${parsed.assets_inlined} inlineados, 0 restantes.`,
  );
  console.log(`Relatório de ciclos: ${report}`);
}

// AssetRipper recovers signatures but not IL2CPP method bodies. Apply reconstructed
// scripts from tools/patches/ over the exported stubs so boot logic exists in the build.
async function applyScriptPatches(project: string) {
  const patches = join(import.meta.dir, "patches");
  if (!(await stat(patches).catch(() => null))?.isDirectory()) return;
  const scripts = join(project, "Assets/Scripts/Assembly-CSharp");
  for await (const name of new Bun.Glob("*.cs").scan({ cwd: patches })) {
    const target = join(scripts, name);
    if (!(await Bun.file(target).exists())) {
      throw new Error(`Patch sem destino na exportação: ${name}`);
    }
    await copyFile(join(patches, name), target);
    console.log(`Patch de script aplicado: ${name}`);
  }
}

// The extracted UnityEngine.UI plugin loads in Unity 6 but its Graphic types never
// register with the engine Canvas, so nothing draws. Swap it for the bundled
// com.unity.ugui package and rebind scene/prefab script references to the package.
async function rebindUgui(project: string, run: string) {
  const python = Bun.which("python3");
  if (!python) throw new Error("python3 é necessário para o rebind de scripts uGUI.");
  const script = join(import.meta.dir, "rebind_ugui_scripts.py");
  const report = join(run, "ugui-rebind.json");

  const manifestPath = join(project, "Packages/manifest.json");
  const manifest = JSON.parse(await Bun.file(manifestPath).text()) as { dependencies: Record<string, string> };
  manifest.dependencies["com.unity.ugui"] = "2.0.0";
  await Bun.write(manifestPath, JSON.stringify(manifest, null, 2) + "\n");

  // com.unity.ugui 2.0 bundles TextMeshPro; keep the old TMP plugin out or its
  // duplicate TMPro types make the package sources ambiguous (CS0121).
  for (const name of ["UnityEngine.UI.dll", "UnityEngine.UI.dll.meta",
                      "Unity.TextMeshPro.dll", "Unity.TextMeshPro.dll.meta"]) {
    const plugin = join(project, "Assets/Plugins", name);
    if (await Bun.file(plugin).exists()) await Bun.file(plugin).delete();
  }

  const apply = Bun.spawnSync([python, script, project, "--apply", "--json-out", report],
    { stdout: "inherit", stderr: "inherit" });
  if (apply.exitCode !== 0) {
    throw new Error(`Rebind uGUI falhou (exit ${apply.exitCode}). Relatório: ${report}`);
  }
  const verifyRun = Bun.spawnSync([python, script, project, "--verify"],
    { stdout: "inherit", stderr: "inherit" });
  if (verifyRun.exitCode !== 0) {
    throw new Error(`Referências ao plugin uGUI restantes após o rebind. Relatório: ${report}`);
  }
  const parsed = JSON.parse(await Bun.file(report).text()) as { rewritten: number };
  console.log(`Scripts uGUI religados ao pacote: ${parsed.rewritten} referências.`);
}

// Large exported stubs (PanelManager, DataManager) keep their signatures; only
// reconstructed method bodies are spliced in from tools/patches/bodies/.
async function applyBodyPatches(project: string, run: string) {
  const python = Bun.which("python3");
  if (!python) throw new Error("python3 é necessário para os patches de corpo de método.");
  const script = join(import.meta.dir, "apply_body_patches.py");
  const report = join(run, "body-patches.json");

  const apply = Bun.spawnSync([python, script, project, "--apply", "--json-out", report],
    { stdout: "inherit", stderr: "inherit" });
  if (apply.exitCode !== 0) {
    throw new Error(`Patches de corpo falharam (exit ${apply.exitCode}). Relatório: ${report}`);
  }
  const verifyRun = Bun.spawnSync([python, script, project, "--verify"],
    { stdout: "inherit", stderr: "inherit" });
  if (verifyRun.exitCode !== 0) {
    throw new Error(`Corpos reconstruídos ausentes após aplicação. Relatório: ${report}`);
  }
  const parsed = JSON.parse(await Bun.file(report).text()) as { applied: string[] };
  for (const item of parsed.applied) console.log(`Corpo de método aplicado: ${item}`);
}

// The dataset .csd binaries ship as APK assets (asset-pack APK inside the
// XAPK) and never reach the AssetRipper export. Embed them under
// Assets/StreamingAssets so the Linux player can copy/load them at runtime
// exactly like the Android build does from its APK assets.
async function ensureDatasetStreamingAssets(project: string, input: string) {
  const python = Bun.which("python3");
  if (!python) throw new Error("python3 é necessário para embutir os datasets.");
  const script = join(import.meta.dir, "copy_datasets.py");
  const run = Bun.spawnSync([python, script, input, project], { stdout: "pipe", stderr: "inherit" });
  if (run.exitCode !== 0) {
    throw new Error(`Cópia de datasets falhou (exit ${run.exitCode}).`);
  }
  const count = run.stdout.toString().trim();
  console.log(`Datasets copiados para StreamingAssets: ${count} arquivos.`);
}


async function main(args: string[]) {
  if (args.length === 1 && args[0] === "--help") {
    console.log(usage);
    return;
  }

  const exportOnly = args[0] === "--export-only";
  const packages = exportOnly ? args.slice(1) : args;
  if (packages.length !== 1 || ![".apk", ".xapk"].includes(extname(packages[0]).toLowerCase())) {
    throw new Error(usage);
  }
  const input = await realpath(packages[0]);
  if (!(await stat(input)).isFile()) throw new Error(`Pacote inválido: ${input}`);

  const unityPath = process.env.UNITY ?? join(process.env.HOME ?? "", "Unity/Hub/Editor", version, "Editor/Unity");
  const unity = isAbsolute(unityPath) ? unityPath : Bun.which(unityPath);
  if (!exportOnly) {
    if (!unity) throw new Error("Defina UNITY com o caminho do Editor.");
    await access(unity, constants.X_OK);
    const check = Bun.spawnSync([unity, "-version"]);
    if (check.exitCode !== 0 || check.stdout.toString().trim() !== version) {
      throw new Error(`O build requer Unity ${version}.`);
    }
  }

  const outputRoot = join(root, "unity-build");
  await mkdir(outputRoot, { recursive: true });
  const run = await mkdtemp(join(outputRoot, "rebuild-"));
  console.log(`Execução local: ${run}`);
  const project = await exportProject(input, run);
  await repairSceneCycles(project, run);
  await rebindUgui(project, run);
  await applyScriptPatches(project);
  await applyBodyPatches(project, run);
  await ensureDatasetStreamingAssets(project, input);
  if (exportOnly) {
    console.log(`Projeto exportado: ${project}`);
    return;
  }

  // AssetRipper emits this internal DOTS attribute on a generated registration class.
  const scripts = join(project, "Assets/Scripts/Assembly-CSharp");
  for await (const name of new Bun.Glob("__JobReflectionRegistrationOutput__*.cs").scan({ cwd: scripts })) {
    const path = join(scripts, name);
    const original = await Bun.file(path).text();
    const patched = original.replace(/^\[Unity\.Jobs\.DOTSCompilerGenerated\][ \t]*\r?\n/m, "");
    if (original !== patched) await Bun.write(path, patched);
  }

  const helper = join(project, "Assets/Editor/Fcm26LocalBuild.cs");
  await mkdir(dirname(helper), { recursive: true });
  await copyFile(join(import.meta.dir, "Fcm26LocalBuild.cs"), helper, constants.COPYFILE_EXCL);
  const player = join(run, "linux", "FCM26.x86_64");
  const log = join(run, "unity.log");
  let importCycle = false;
  const builder = Bun.spawn(
    [unity!, "-batchmode", "-nographics", "-quit", "-buildTarget", "Linux64",
      "-projectPath", project, "-executeMethod", "Fcm26LocalBuild.Build", "-logFile", log],
    { env: { ...process.env, FCM26_LINUX_PLAYER: player }, stdout: "inherit", stderr: "inherit" },
  );
  const monitor = setInterval(async () => {
    const contents = await Bun.file(log).text().catch(() => "");
    const repetitions = contents.match(/Do not use ReadObjectThreaded on scene objects!/g)?.length ?? 0;
    if (repetitions >= 3) {
      importCycle = true;
      builder.kill(15);
    }
  }, 2_000);
  const timeout = setTimeout(() => builder.kill(9), 60 * 60 * 1000);
  try {
    const code = await builder.exited;
    if (importCycle) {
      throw new Error(`Unity encontrou um ciclo de importação de referências entre cenas. Log: ${log}`);
    }
    if (code !== 0 || !(await Bun.file(player).exists())) {
      throw new Error(`Build Linux falhou (Unity: ${code}). Log: ${log}`);
    }
  } finally {
    clearTimeout(timeout);
    clearInterval(monitor);
  }
  console.log(`Player Linux: ${player}`);
}

try {
  await main(Bun.argv.slice(2));
} catch (error) {
  console.error(error instanceof Error ? error.message : error);
  process.exitCode = 1;
}
