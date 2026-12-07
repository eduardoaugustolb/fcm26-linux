import { assetUrl, callEngine, ClubOption, CountryOption, GameState } from "../bridge";
import { Scene3D } from "../render3d";

const FLAG_BY_NATION: Record<number, string> = {
  1: "Agrentina.png", 3: "Brazil.png", 109: "Mexico.png", 112: "USA.png",
  217: "Russia.png", 219: "Turkey.png", 302: "Belgium.png", 308: "England.png",
  311: "France.png", 313: "Germany.png", 320: "Italy.png", 326: "Holland.png",
  329: "Portugal.png", 332: "Scotland.png", 333: "Serbia.png", 336: "Spain.png",
};

const SKINS: Array<[number, number, number]> = [
  [0.95, 0.80, 0.70], [0.87, 0.69, 0.56], [0.76, 0.56, 0.42], [0.56, 0.38, 0.26], [0.36, 0.24, 0.17],
];
const HAIRS: Array<[number, number, number]> = [
  [0.12, 0.10, 0.09], [0.32, 0.20, 0.12], [0.65, 0.50, 0.24], [0.65, 0.25, 0.12], [0.75, 0.75, 0.78],
];
const STYLES = [
  { id: "Tático", desc: "Bônus em organização defensiva e posse" },
  { id: "Motivador", desc: "Recupera moral mais rápido no intervalo" },
  { id: "Gestor", desc: "Negociações mais favoráveis no mercado" },
  { id: "Formador", desc: "Evolui jovens da base com mais rapidez" },
];

export async function renderNewGame(root: HTMLElement, onReady: (state: GameState) => void) {
  const countries = await callEngine<CountryOption[]>("getCountries");
  let step = 1;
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
  let gender = 0, face = 0, skin = 1, hair = 1, hairColor = 0, beard = 0, glasses = 0, hat = 0, clothes = 1;
  let scene: Scene3D | null = null;

  const flagImg = (nid: number) => FLAG_BY_NATION[nid]
    ? `<img src="${assetUrl("sprites/" + FLAG_BY_NATION[nid])}" alt="" />`
    : `<span class="badge">🌍</span>`;

  const mount3D = () => {
    scene?.destroy();
    scene = null;
    const cv = root.querySelector("#avatar-3d") as HTMLCanvasElement | null;
    if (!cv) return;
    scene = new Scene3D(cv, 2.35, -0.95);
    const sc = SKINS[skin];
    const hc = HAIRS[hairColor];
    scene.addObj("_F_Body_Legs.obj", sc);
    scene.addObj("_F_Shoes.obj", [0.12, 0.12, 0.14]);
    scene.addObj(gender === 0 ? "_M_Trousers_Suit_.obj" : "_F_TracksuitTrousers.obj", [0.14, 0.17, 0.24]);
    scene.addObj(`Top_${((clothes - 1) % 6) + 1}_Clothes.obj`, [0.18, 0.25, 0.42]);
    scene.addObj(`_E_Head_0${face % 8}.obj`, sc);
    scene.addObj(`_F_Hair_0${((hair - 1) % 8) + 1}_.obj`, hc);
    if (gender === 0 && beard > 0) scene.addObj(`Beard_${beard}.obj`, hc);
    if (glasses > 0) scene.addObj(glasses === 1 ? "Glass_h.obj" : `Glass_h${glasses - 1}.obj`, [0.1, 0.1, 0.1]);
    if (hat > 0) scene.addObj("Baseball_Hat.obj", [0.12, 0.35, 0.72]);
  };

  const draw = () => {
    const steps = ["1. Aparência 3D", "2. Identidade", "3. País", "4. Liga & Clube"];
    let body = "";

    if (step === 1) {
      const cyc = (id: string, label: string, val: string) =>
        `<div class="opt-row"><span>${label}</span><div style="display:flex;gap:6px;align-items:center;"><button class="btn" data-prev="${id}">&lt;</button><strong style="min-width:68px;text-align:center;">${val}</strong><button class="btn" data-next="${id}">&gt;</button></div></div>`;
      body = `
        <div class="grid-2" style="align-items:start;">
          <div class="card" style="text-align:center;">
            <canvas id="avatar-3d" width="380" height="440" style="width:100%;max-width:380px;height:420px;border-radius:12px;border:1px solid var(--border);cursor:grab;"></canvas>
            <div style="color:var(--muted);font-size:12px;margin-top:6px;">Arraste para girar o treinador 3D</div>
            <button id="btn-rand" class="btn" style="margin-top:10px;">Aleatório</button>
          </div>
          <div class="card" style="display:grid;gap:8px;">
            <h3>Customizar Treinador</h3>
            ${cyc("gender", "Gênero", gender === 0 ? "Masculino" : "Feminino")}
            ${cyc("face", "Rosto", `#${face + 1}`)}
            <div class="opt-row"><span>Pele</span><div class="swatch-row">${SKINS.map((c, i) => `<button class="swatch ${i === skin ? "selected" : ""}" data-skin="${i}" style="background:rgb(${c.map((x) => Math.round(x * 255)).join(",")})"></button>`).join("")}</div></div>
            ${cyc("hair", "Cabelo", `#${hair}`)}
            <div class="opt-row"><span>Cor Cabelo</span><div class="swatch-row">${HAIRS.map((c, i) => `<button class="swatch ${i === hairColor ? "selected" : ""}" data-hcol="${i}" style="background:rgb(${c.map((x) => Math.round(x * 255)).join(",")})"></button>`).join("")}</div></div>
            ${cyc("beard", "Barba", beard === 0 ? "Sem" : `#${beard}`)}
            ${cyc("glasses", "Óculos", glasses === 0 ? "Sem" : `#${glasses}`)}
            ${cyc("hat", "Chapéu", hat === 0 ? "Sem" : "Boné")}
            ${cyc("clothes", "Traje", `#${clothes}`)}
            <button id="btn-step-next" class="btn btn-primary" style="margin-top:6px;">Próximo: Identidade →</button>
          </div>
        </div>`;
    } else if (step === 2) {
      body = `
        <div class="card" style="max-width:860px;margin:0 auto;display:grid;gap:14px;">
          <div class="grid-2">
            <div><label>Nome do Treinador</label><input id="mgr-name" value="${mgrName}" /></div>
            <div><label>Idade</label><div class="opt-row"><button id="age-dec" class="btn">-</button><strong>${mgrAge} anos</strong><button id="age-inc" class="btn">+</button></div></div>
          </div>
          <div>
            <label>Nacionalidade</label>
            <div class="flag-grid">
              ${countries.filter((c) => FLAG_BY_NATION[c.nationId]).map((c) => `
                <button class="choice-card ${mgrNat === c.name ? "selected" : ""}" data-nat="${c.name}">
                  ${flagImg(c.nationId)}<span style="font-size:12px;">${c.name}</span>
                </button>`).join("")}
            </div>
          </div>
          <div>
            <label>Estilo de Gestão</label>
            <div class="grid-2">
              ${STYLES.map((s) => `
                <button class="choice-card ${mgrStyle === s.id ? "selected" : ""}" data-style="${s.id}" style="align-items:flex-start;text-align:left;padding:12px;">
                  <strong>${s.id}</strong><span style="font-size:12px;color:var(--muted);">${s.desc}</span>
                </button>`).join("")}
            </div>
          </div>
          <div style="display:flex;justify-content:space-between;">
            <button id="btn-step-prev" class="btn">← Aparência</button>
            <button id="btn-step-next" class="btn btn-primary">Próximo: Escolher País →</button>
          </div>
        </div>`;
    } else if (step === 3) {
      body = `
        <div class="card" style="max-width:960px;margin:0 auto;">
          <h3 style="margin-bottom:12px;">Escolha o País da Carreira</h3>
          <div class="flag-grid" style="margin-bottom:16px;">
            ${countries.map((c) => `
              <button class="choice-card ${selectedNation?.nationId === c.nationId ? "selected" : ""}" data-country="${c.nationId}">
                ${flagImg(c.nationId)}<strong>${c.name}</strong>
                <span style="font-size:11px;color:var(--muted);">${c.leagues.length} liga(s)</span>
              </button>`).join("")}
          </div>
          <div style="display:flex;justify-content:space-between;">
            <button id="btn-step-prev" class="btn">← Identidade</button>
            <button id="btn-step-next" class="btn btn-primary">Próximo: Liga & Clube →</button>
          </div>
        </div>`;
    } else {
      body = `
        <div class="card" style="max-width:980px;margin:0 auto;">
          <div style="display:flex;gap:8px;flex-wrap:wrap;margin-bottom:14px;">
            ${(selectedNation?.leagues ?? []).map((l) => `
              <button class="btn ${l.division === selectedDiv ? "btn-primary" : ""}" data-div="${l.division}">${l.name}</button>
            `).join("")}
          </div>
          <div class="flag-grid" style="grid-template-columns:repeat(auto-fill,minmax(190px,1fr));max-height:380px;overflow-y:auto;margin-bottom:16px;">
            ${clubs.map((c) => `
              <button class="choice-card ${c.id === selectedClubId ? "selected" : ""}" data-club="${c.id}" style="align-items:flex-start;text-align:left;padding:12px;">
                <div style="display:flex;gap:6px;align-items:center;">
                  <span style="width:14px;height:14px;border-radius:3px;background:#${c.colors[0]};border:1px solid #fff4"></span>
                  <span style="width:14px;height:14px;border-radius:3px;background:#${c.colors[1]};border:1px solid #fff4"></span>
                  <strong>${c.name}</strong>
                </div>
                <span style="font-size:11px;color:var(--muted);">${c.stadium}</span>
              </button>`).join("")}
          </div>
          <div style="display:flex;justify-content:space-between;">
            <button id="btn-step-prev" class="btn">← Países</button>
            <button id="btn-start" class="btn btn-green" style="padding:12px 28px;font-size:15px;">Iniciar Carreira</button>
          </div>
        </div>`;
    }

    root.innerHTML = `
      <div style="max-width:1080px;margin:16px auto;width:100%;padding:0 20px;overflow-y:auto;">
        <div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:14px;">
          <img src="${assetUrl("sprites/FCM26logo.png")}" alt="FCM26" style="height:44px;" />
          <button id="btn-load-save" class="btn">Carregar Save</button>
        </div>
        <div class="stepper">
          ${steps.map((lbl, idx) => `<button class="step-pill ${step === idx + 1 ? "active" : step > idx + 1 ? "done" : ""}" data-go="${idx + 1}">${lbl}</button>`).join("")}
        </div>
        ${body}
      </div>`;

    mount3D();
    root.querySelectorAll("[data-go]").forEach((b) => b.addEventListener("click", () => { step = Number(b.getAttribute("data-go")); draw(); }));
    root.querySelector("#btn-step-prev")?.addEventListener("click", () => { step--; draw(); });
    root.querySelector("#btn-step-next")?.addEventListener("click", () => { step++; draw(); });
    root.querySelector("#btn-load-save")?.addEventListener("click", async () => {
      const s = await callEngine<GameState>("load");
      if (s.careerStarted) onReady(s);
    });

    const adj = (k: string, d: number) => {
      if (k === "gender") gender = gender === 0 ? 1 : 0;
      if (k === "face") face = (face + d + 8) % 8;
      if (k === "hair") hair = ((hair - 1 + d + 8) % 8) + 1;
      if (k === "beard") beard = (beard + d + 7) % 7;
      if (k === "glasses") glasses = (glasses + d + 7) % 7;
      if (k === "hat") hat = hat === 0 ? 1 : 0;
      if (k === "clothes") clothes = ((clothes - 1 + d + 6) % 6) + 1;
      draw();
    };
    root.querySelectorAll("[data-prev]").forEach((b) => b.addEventListener("click", () => adj(b.getAttribute("data-prev")!, -1)));
    root.querySelectorAll("[data-next]").forEach((b) => b.addEventListener("click", () => adj(b.getAttribute("data-next")!, 1)));
    root.querySelectorAll("[data-skin]").forEach((b) => b.addEventListener("click", () => { skin = Number(b.getAttribute("data-skin")); draw(); }));
    root.querySelectorAll("[data-hcol]").forEach((b) => b.addEventListener("click", () => { hairColor = Number(b.getAttribute("data-hcol")); draw(); }));
    root.querySelector("#btn-rand")?.addEventListener("click", () => {
      face = Math.floor(Math.random() * 8); skin = Math.floor(Math.random() * 5);
      hair = 1 + Math.floor(Math.random() * 8); hairColor = Math.floor(Math.random() * 5);
      beard = Math.floor(Math.random() * 7); glasses = Math.floor(Math.random() * 4);
      clothes = 1 + Math.floor(Math.random() * 6);
      draw();
    });

    root.querySelector("#mgr-name")?.addEventListener("input", (e) => { mgrName = (e.target as HTMLInputElement).value; });
    root.querySelector("#age-dec")?.addEventListener("click", () => { mgrAge = Math.max(22, mgrAge - 1); draw(); });
    root.querySelector("#age-inc")?.addEventListener("click", () => { mgrAge = Math.min(75, mgrAge + 1); draw(); });
    root.querySelectorAll("[data-nat]").forEach((b) => b.addEventListener("click", () => { mgrNat = b.getAttribute("data-nat")!; draw(); }));
    root.querySelectorAll("[data-style]").forEach((b) => b.addEventListener("click", () => { mgrStyle = b.getAttribute("data-style")!; draw(); }));

    root.querySelectorAll("[data-country]").forEach((b) => b.addEventListener("click", async () => {
      const nid = Number(b.getAttribute("data-country"));
      selectedNation = countries.find((c) => c.nationId === nid) ?? countries[0];
      selectedDiv = selectedNation.leagues[0]?.division ?? 0;
      clubs = await callEngine<ClubOption[]>("getClubs", { nationId: selectedNation.nationId, division: selectedDiv });
      selectedClubId = clubs[0]?.id ?? 0;
      step = 4;
      draw();
    }));
    root.querySelectorAll("[data-div]").forEach((b) => b.addEventListener("click", async () => {
      selectedDiv = Number(b.getAttribute("data-div"));
      clubs = await callEngine<ClubOption[]>("getClubs", { nationId: selectedNation.nationId, division: selectedDiv });
      selectedClubId = clubs[0]?.id ?? 0;
      draw();
    }));
    root.querySelectorAll("[data-club]").forEach((b) => b.addEventListener("click", () => { selectedClubId = Number(b.getAttribute("data-club")); draw(); }));
    root.querySelector("#btn-start")?.addEventListener("click", async () => {
      scene?.destroy();
      const s = await callEngine<GameState>("createCareer", {
        name: mgrName, nationality: mgrNat, age: mgrAge, style: mgrStyle,
        gender, face: face + 1, hair, clothes, clubId: selectedClubId,
      });
      onReady(s);
    });
  };
  draw();
}
