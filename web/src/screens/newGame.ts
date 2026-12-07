import { assetUrl, callEngine, ClubOption, CountryOption, GameState } from "../bridge";
import { Scene3D } from "../render3d";

export async function renderNewGame(root: HTMLElement, onReady: (state: GameState) => void) {
  const countries = await callEngine<CountryOption[]>("getCountries");
  let selectedNation = countries.find((c) => c.nationId === 3) ?? countries[0];
  let selectedDiv = selectedNation?.leagues[0]?.division ?? 0;
  let clubs: ClubOption[] = selectedNation
    ? await callEngine<ClubOption[]>("getClubs", { nationId: selectedNation.nationId, division: selectedDiv })
    : [];
  let selectedClubId = clubs[0]?.id ?? 0;

  let mgrName = "Eduardo Silva";
  let mgrNat = "Brasil";
  let mgrAge = 35;
  let mgrStyle = "Tático";
  let gender = 0;
  let faceIdx = 1;
  let kitIdx = 1;
  let view3d = true;
  let scene: Scene3D | null = null;

  const avatarFaceUrl = () => {
    if (gender === 1) {
      const f = String((faceIdx - 1) % 8).padStart(2, "0");
      return assetUrl(`sprites/Avatar_Female_AFace_${f}.png`);
    }
    const f = String(((faceIdx - 1) % 16) + 1).padStart(3, "0");
    return assetUrl(`sprites/Avatar_Male_AFace_${f}.png`);
  };

  const draw = () => {
    root.innerHTML = `
      <div style="max-width: 1080px; margin: 24px auto; width: 100%; padding: 0 20px; overflow-y: auto;">
        <div style="display:flex; align-items:center; justify-content:space-between; margin-bottom:20px;">
          <img src="${assetUrl("sprites/FCM26logo.png")}" alt="FCM26" style="height:48px;" />
          <button id="btn-load-save" class="btn">Carregar Save Existente</button>
        </div>
        <div class="grid-2">
          <div class="card">
            <h2>1. Criar Treinador</h2>
            <div class="avatar-preview">
              ${view3d
                ? `<canvas id="avatar-3d" width="140" height="140" style="width:100%;height:100%;"></canvas>`
                : `<img src="${assetUrl(gender === 1 ? "sprites/Avatar_Female_headbase.png" : "sprites/Avatar_Male_Kit_0" + ((kitIdx % 8) + 1) + ".png")}" onerror="this.style.display='none'" /><img src="${avatarFaceUrl()}" />`}
            </div>
            <div style="display:flex; gap:8px; justify-content:center; margin-bottom:14px; flex-wrap:wrap;">
              <button id="btn-3d" class="btn btn-primary">${view3d ? "Modo 3D" : "Modo 2D"}</button>
              <button id="btn-gender" class="btn">${gender === 0 ? "Masculino" : "Feminino"}</button>
              <button id="btn-face" class="btn">Rosto #${faceIdx}</button>
              <button id="btn-kit" class="btn">Traje #${kitIdx}</button>
            </div>
            <div style="display:grid; gap:10px;">
              <div><label>Nome do Treinador</label><input id="mgr-name" value="${mgrName}" /></div>
              <div class="grid-2">
                <div><label>Nacionalidade</label><input id="mgr-nat" value="${mgrNat}" /></div>
                <div><label>Idade</label><input id="mgr-age" type="number" min="22" max="75" value="${mgrAge}" /></div>
              </div>
              <div>
                <label>Estilo de Gestão</label>
                <select id="mgr-style">
                  ${["Tático", "Motivador", "Gestor", "Formador"]
                    .map((s) => `<option value="${s}" ${s === mgrStyle ? "selected" : ""}>${s}</option>`)
                    .join("")}
                </select>
              </div>
            </div>
          </div>

          <div class="card">
            <h2>2. Escolher País, Liga e Clube</h2>
            <div class="grid-2" style="margin-bottom:12px;">
              <div>
                <label>País / Região</label>
                <select id="sel-country">
                  ${countries.map((c) => `<option value="${c.nationId}" ${c.nationId === selectedNation?.nationId ? "selected" : ""}>${c.name}</option>`).join("")}
                </select>
              </div>
              <div>
                <label>Liga / Divisão</label>
                <select id="sel-league">
                  ${(selectedNation?.leagues ?? []).map((l) => `<option value="${l.division}" ${l.division === selectedDiv ? "selected" : ""}>${l.name}</option>`).join("")}
                </select>
              </div>
            </div>
            <div style="max-height:290px; overflow-y:auto; border:1px solid var(--border); border-radius:8px; margin-bottom:14px;">
              <table>
                <thead><tr><th>Clube</th><th>Estádio</th><th>Cores</th></tr></thead>
                <tbody>
                  ${clubs.map((c) => `
                    <tr data-club="${c.id}" style="cursor:pointer; background:${c.id === selectedClubId ? "var(--panel-alt)" : "transparent"}">
                      <td><strong>${c.name}</strong></td>
                      <td style="color:var(--muted)">${c.stadium}</td>
                      <td>
                        <span style="display:inline-block;width:14px;height:14px;border-radius:3px;background:#${c.colors[0]};border:1px solid #fff3"></span>
                        <span style="display:inline-block;width:14px;height:14px;border-radius:3px;background:#${c.colors[1]};border:1px solid #fff3"></span>
                      </td>
                    </tr>`).join("")}
                </tbody>
              </table>
            </div>
            <button id="btn-start" class="btn btn-green" style="width:100%; padding:12px; font-size:15px;">
              Iniciar Carreira
            </button>
          </div>
        </div>
      </div>
    `;

    scene?.destroy();
    scene = null;
    if (view3d) {
      const cv = root.querySelector("#avatar-3d") as HTMLCanvasElement | null;
      if (cv) {
        scene = new Scene3D(cv, 0.42, -0.02);
        const h = String((faceIdx - 1) % 8).padStart(2, "0");
        scene.addObj(`_E_Head_${h}.obj`, [0.88, 0.72, 0.62], 0, -0.1, 0, 1);
        scene.addObj(`_F_Hair_0${((kitIdx - 1) % 8) + 1}_.obj`, [0.18, 0.14, 0.12], 0, -0.1, 0, 1);
        if (gender === 0) scene.addObj(`Beard_${((faceIdx - 1) % 6) + 1}.obj`, [0.18, 0.14, 0.12], 0, -0.1, 0, 1);
      }
    }
    root.querySelector("#btn-3d")?.addEventListener("click", () => { view3d = !view3d; draw(); });
    root.querySelector("#btn-gender")?.addEventListener("click", () => { gender = gender === 0 ? 1 : 0; draw(); });
    root.querySelector("#btn-face")?.addEventListener("click", () => { faceIdx = (faceIdx % 16) + 1; draw(); });
    root.querySelector("#btn-kit")?.addEventListener("click", () => { kitIdx = (kitIdx % 8) + 1; draw(); });
    root.querySelector("#mgr-name")?.addEventListener("input", (e) => { mgrName = (e.target as HTMLInputElement).value; });
    root.querySelector("#mgr-nat")?.addEventListener("input", (e) => { mgrNat = (e.target as HTMLInputElement).value; });
    root.querySelector("#mgr-age")?.addEventListener("input", (e) => { mgrAge = Number((e.target as HTMLInputElement).value) || 35; });
    root.querySelector("#mgr-style")?.addEventListener("change", (e) => { mgrStyle = (e.target as HTMLSelectElement).value; });

    root.querySelector("#sel-country")?.addEventListener("change", async (e) => {
      const nid = Number((e.target as HTMLSelectElement).value);
      selectedNation = countries.find((c) => c.nationId === nid) ?? countries[0];
      selectedDiv = selectedNation.leagues[0]?.division ?? 0;
      clubs = await callEngine<ClubOption[]>("getClubs", { nationId: selectedNation.nationId, division: selectedDiv });
      selectedClubId = clubs[0]?.id ?? 0;
      draw();
    });
    root.querySelector("#sel-league")?.addEventListener("change", async (e) => {
      selectedDiv = Number((e.target as HTMLSelectElement).value);
      clubs = await callEngine<ClubOption[]>("getClubs", { nationId: selectedNation.nationId, division: selectedDiv });
      selectedClubId = clubs[0]?.id ?? 0;
      draw();
    });
    root.querySelectorAll("tr[data-club]").forEach((row) => {
      row.addEventListener("click", () => {
        selectedClubId = Number(row.getAttribute("data-club"));
        draw();
      });
    });
    root.querySelector("#btn-load-save")?.addEventListener("click", async () => {
      const state = await callEngine<GameState>("load");
      if (state.careerStarted) onReady(state);
    });
    root.querySelector("#btn-start")?.addEventListener("click", async () => {
      const state = await callEngine<GameState>("createCareer", {
        name: mgrName, nationality: mgrNat, age: mgrAge, style: mgrStyle,
        gender, face: faceIdx, clothes: kitIdx, clubId: selectedClubId,
      });
      onReady(state);
    });
  };
  draw();
}
