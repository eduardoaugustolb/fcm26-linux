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
  { id: "Tático", desc: "Controle de posse e organização defensiva" },
  { id: "Motivador", desc: "Recupera moral no intervalo e clássicos" },
  { id: "Gestor", desc: "Negociações mais favoráveis no mercado" },
  { id: "Formador", desc: "Evolui jovens da base com mais rapidez" },
];
const ROWS = ["gender", "face", "skin", "hair", "hcol", "beard", "glasses", "hat", "clothes"];

export async function renderNewGame(root: HTMLElement, onReady: (state: GameState) => void) {
  const countries = await callEngine<CountryOption[]>("getCountries");
  let step = 1;
  let focusRow = 0;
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
    : `<span class="tag">INT</span>`;

  const mount3D = () => {
    scene?.destroy();
    scene = null;
    const cv = root.querySelector("#avatar-3d") as HTMLCanvasElement | null;
    if (!cv) return;
    scene = new Scene3D(cv, 2.85, -0.96);
    const sc = SKINS[skin];
    const hc = HAIRS[hairColor];
    const topIdx = ((clothes - 1) % 6) + 1;
    const skinTex = gender === 0 ? "_Male_Skin.png" : "_S_Female_Skin.png";
    const hairTex = gender === 0 ? "_S_Male_Hair.png" : "_S_Female_Hair.png";
    const topTex = topIdx <= 3 ? `_M_Clothes_top_${topIdx}.png` : topIdx === 4 ? "_M_Clothes_top_5_8.png" : `_M_Clothes_top_${topIdx}.png`;
    const hairNum = gender === 0 ? (5 + ((hair - 1) % 8)) : (1 + ((hair - 1) % 4));
    const hairFile = hairNum >= 10 ? `_F_Hair_${hairNum}_.obj` : `_F_Hair_0${hairNum}_.obj`;
    const skinTint: [number, number, number] = [
      Math.min(1, sc[0] * 1.15), Math.min(1, sc[1] * 1.15), Math.min(1, sc[2] * 1.15),
    ];
    scene.addObj("_F_Shoes.obj", [0.12, 0.12, 0.14], 0, 0, 0, 1, "_M_Clothes_Shoes.png", 1, [0.22, 0.22, 0.25], [0.9, 0.9, 0.9]);
    scene.addObj(gender === 0 ? "_M_Trousers_Suit_.obj" : "_F_TracksuitTrousers.obj", [0.14, 0.17, 0.24], 0, 0, 0, 1, "_M_Trousers_Suit.png", 1, [0.1, 0.12, 0.16], [0.25, 0.25, 0.28]);
    scene.addObj(`Top_${topIdx}_Skin${topIdx === 4 ? "_" : ""}.obj`, skinTint, 0, 0, 0, 1, skinTex, 0);
    scene.addObj(`Top_${topIdx}_Clothes.obj`, [0.16, 0.24, 0.42], 0, 0, 0, 1, topTex, 1, [0.92, 0.92, 0.95], [0.95, 0.55, 0.12]);
    scene.addObj(`_E_Head_0${face % 8}.obj`, skinTint, 0, 0, 0, 1, skinTex, 0);
    scene.addObj(hairFile, hc, 0, 0, 0, 1, hairTex, 0);
    if (gender === 0 && beard > 0) scene.addObj(`Beard_${beard}.obj`, hc, 0, 0, 0, 1, hairTex, 0);
    if (glasses > 0) scene.addObj(glasses === 1 ? "Glass_h.obj" : `Glass_h${glasses - 1}.obj`, [0.1, 0.1, 0.1]);
    if (hat > 0) scene.addObj("Baseball_Hat.obj", [0.95, 0.55, 0.12], 0, 0, 0, 1, "_M_Clothes_Baseball_Hat.png", 1);
  };

  const adj = (k: string, d: number) => {
    if (k === "gender") gender = gender === 0 ? 1 : 0;
    if (k === "face") face = (face + d + 8) % 8;
    if (k === "skin") skin = (skin + d + SKINS.length) % SKINS.length;
    if (k === "hair") hair = ((hair - 1 + d + 8) % 8) + 1;
    if (k === "hcol") hairColor = (hairColor + d + HAIRS.length) % HAIRS.length;
    if (k === "beard") beard = (beard + d + 7) % 7;
    if (k === "glasses") glasses = (glasses + d + 7) % 7;
    if (k === "hat") hat = hat === 0 ? 1 : 0;
    if (k === "clothes") clothes = ((clothes - 1 + d + 6) % 6) + 1;
  };

  const randomize = () => {
    face = Math.floor(Math.random() * 8); skin = Math.floor(Math.random() * 5);
    hair = 1 + Math.floor(Math.random() * 8); hairColor = Math.floor(Math.random() * 5);
    beard = Math.floor(Math.random() * 7); glasses = Math.floor(Math.random() * 4);
    clothes = 1 + Math.floor(Math.random() * 6);
  };

  const finishCareer = async () => {
    scene?.destroy();
    window.removeEventListener("keydown", onKey);
    const s = await callEngine<GameState>("createCareer", {
      name: mgrName, nationality: mgrNat, age: mgrAge, style: mgrStyle,
      gender, face: face + 1, hair, clothes, clubId: selectedClubId,
    });
    onReady(s);
  };

  const onKey = (e: KeyboardEvent) => {
    if (document.activeElement?.tagName === "INPUT") {
      if (e.key === "Enter") { step = Math.min(4, step + 1); draw(); }
      return;
    }
    if (e.key === "Escape" && step > 1) { step--; draw(); }
    else if (e.key === "Enter") {
      if (step < 4) { step++; draw(); }
      else finishCareer();
    } else if ((e.key === "r" || e.key === "R") && step === 1) {
      randomize(); draw();
    } else if (step === 1 && e.key === "ArrowDown") {
      e.preventDefault(); focusRow = (focusRow + 1) % ROWS.length; draw();
    } else if (step === 1 && e.key === "ArrowUp") {
      e.preventDefault(); focusRow = (focusRow - 1 + ROWS.length) % ROWS.length; draw();
    } else if (step === 1 && (e.key === "ArrowLeft" || e.key === "ArrowRight")) {
      e.preventDefault(); adj(ROWS[focusRow], e.key === "ArrowRight" ? 1 : -1); draw();
    }
  };
  window.addEventListener("keydown", onKey);

  const draw = () => {
    const stages = ["Aparência 3D", "Identidade", "País", "Liga e Clube"];
    let content = "";

    if (step === 1) {
      const cyc = (idx: number, id: string, label: string, val: string) =>
        `<div class="selector-row ${focusRow === idx ? "focused" : ""}" data-row="${idx}">
          <span class="selector-label">${label}</span>
          <div class="selector-ctrl">
            <button class="arrow-btn" data-prev="${id}">&lt;</button>
            <span class="selector-val">${val}</span>
            <button class="arrow-btn" data-next="${id}">&gt;</button>
          </div>
        </div>`;
      content = `
        <div class="scene-grid anim-in">
          <div class="scene-panel">
            <h1 class="scene-title">Criar Treinador</h1>
            <p class="scene-sub">Personalize o visual do seu técnico em tempo real.</p>
            <div class="selector-list">
              ${cyc(0, "gender", "Gênero", gender === 0 ? "Masculino" : "Feminino")}
              ${cyc(1, "face", "Rosto", `#${face + 1}`)}
              <div class="selector-row ${focusRow === 2 ? "focused" : ""}" data-row="2">
                <span class="selector-label">Tom de pele</span>
                <div class="swatch-row">${SKINS.map((c, i) => `<button class="swatch ${i === skin ? "selected" : ""}" data-skin="${i}" style="background:rgb(${c.map((x) => Math.round(x * 255)).join(",")})"></button>`).join("")}</div>
              </div>
              ${cyc(3, "hair", "Cabelo", `#${hair}`)}
              <div class="selector-row ${focusRow === 4 ? "focused" : ""}" data-row="4">
                <span class="selector-label">Cor do cabelo</span>
                <div class="swatch-row">${HAIRS.map((c, i) => `<button class="swatch ${i === hairColor ? "selected" : ""}" data-hcol="${i}" style="background:rgb(${c.map((x) => Math.round(x * 255)).join(",")})"></button>`).join("")}</div>
              </div>
              ${cyc(5, "beard", "Barba", beard === 0 ? "Sem" : `#${beard}`)}
              ${cyc(6, "glasses", "Óculos", glasses === 0 ? "Sem" : `#${glasses}`)}
              ${cyc(7, "hat", "Chapéu", hat === 0 ? "Sem" : "Boné")}
              ${cyc(8, "clothes", "Traje", `#${clothes}`)}
            </div>
          </div>
          <div class="stage-3d">
            <canvas id="avatar-3d" width="540" height="680"></canvas>
            <div class="stage-pedestal"></div>
            <div class="stage-hint">Arraste para girar</div>
          </div>
        </div>`;
    } else if (step === 2) {
      content = `
        <div class="full-stage anim-in">
          <h1 class="scene-title">Identidade e Filosofia</h1>
          <div class="split-2">
            <div><label class="selector-label">Nome do treinador</label><input id="mgr-name" class="g-input" value="${mgrName}" /></div>
            <div><label class="selector-label">Idade</label>
              <div class="selector-row" style="border-bottom:2px solid var(--divider);">
                <span class="selector-val">${mgrAge} anos</span>
                <div class="selector-ctrl"><button id="age-dec" class="arrow-btn">-</button><button id="age-inc" class="arrow-btn">+</button></div>
              </div>
            </div>
          </div>
          <div>
            <div class="selector-label" style="margin-bottom:8px;">Nacionalidade</div>
            <div class="flag-grid">
              ${countries.filter((c) => FLAG_BY_NATION[c.nationId]).map((c) => `
                <button class="tile ${mgrNat === c.name ? "selected" : ""}" data-nat="${c.name}">
                  ${flagImg(c.nationId)}<span>${c.name}</span>
                </button>`).join("")}
            </div>
          </div>
          <div>
            <div class="selector-label" style="margin-bottom:8px;">Estilo de gestão</div>
            <div class="split-2">
              ${STYLES.map((s) => `
                <button class="tile ${mgrStyle === s.id ? "selected" : ""}" data-style="${s.id}" style="flex-direction:column;align-items:flex-start;gap:4px;">
                  <strong style="font-size:16px;">${s.id}</strong>
                  <span style="font-size:12px;color:var(--muted);">${s.desc}</span>
                </button>`).join("")}
            </div>
          </div>
        </div>`;
    } else if (step === 3) {
      content = `
        <div class="full-stage anim-in">
          <h1 class="scene-title">Selecionar País</h1>
          <div class="flag-grid">
            ${countries.map((c) => `
              <button class="tile ${selectedNation?.nationId === c.nationId ? "selected" : ""}" data-country="${c.nationId}">
                ${flagImg(c.nationId)}
                <div><strong>${c.name}</strong><div style="font-size:11px;color:var(--muted);">${c.leagues.length} divisão(ões)</div></div>
              </button>`).join("")}
          </div>
        </div>`;
    } else {
      content = `
        <div class="full-stage anim-in">
          <h1 class="scene-title">Liga e Clube — ${selectedNation?.name}</h1>
          <div style="display:flex;gap:8px;flex-wrap:wrap;">
            ${(selectedNation?.leagues ?? []).map((l) => `
              <button class="g-btn ${l.division === selectedDiv ? "g-btn-accent" : ""}" data-div="${l.division}">${l.name}</button>
            `).join("")}
          </div>
          <div class="flag-grid" style="grid-template-columns:repeat(auto-fill,minmax(210px,1fr));">
            ${clubs.map((c) => `
              <button class="tile ${c.id === selectedClubId ? "selected" : ""}" data-club="${c.id}" style="flex-direction:column;align-items:flex-start;gap:4px;">
                <div style="display:flex;gap:6px;align-items:center;">
                  <span style="width:12px;height:12px;background:#${c.colors[0]};border:1px solid #fff5"></span>
                  <span style="width:12px;height:12px;background:#${c.colors[1]};border:1px solid #fff5"></span>
                  <strong>${c.name}</strong>
                </div>
                <span style="font-size:11px;color:var(--muted);">${c.stadium}</span>
              </button>`).join("")}
          </div>
        </div>`;
    }

    root.innerHTML = `
      <header class="hud-top">
        <div class="hud-brand">
          <img src="${assetUrl("sprites/FCM26logo.png")}" alt="FCM26" />
          <div class="hud-stages">
            ${stages.map((lbl, idx) => `<button class="stage-tab ${step === idx + 1 ? "active" : step > idx + 1 ? "done" : ""}" data-go="${idx + 1}">${lbl}</button>`).join("")}
          </div>
        </div>
        <button id="btn-load-save" class="g-btn">Carregar Save</button>
      </header>
      ${content}
      <footer class="hud-bottom">
        <div class="key-hints">
          ${step === 1 ? `<span><span class="keycap">↑↓</span>Selecionar</span><span><span class="keycap">←→</span>Ajustar</span><span><span class="keycap">R</span>Aleatório</span>` : ""}
          <span><span class="keycap">ESC</span>Voltar</span>
          <span><span class="keycap">ENTER</span>${step < 4 ? "Avançar" : "Iniciar"}</span>
        </div>
        <div style="display:flex;gap:10px;">
          ${step > 1 ? `<button id="btn-prev" class="g-btn">Voltar</button>` : ""}
          ${step === 1 ? `<button id="btn-rand" class="g-btn">Aleatorizar</button>` : ""}
          ${step < 4
            ? `<button id="btn-next" class="g-btn g-btn-accent">Continuar</button>`
            : `<button id="btn-start" class="g-btn g-btn-green">Iniciar Carreira</button>`}
        </div>
      </footer>`;

    mount3D();
    root.querySelectorAll("[data-go]").forEach((b) => b.addEventListener("click", () => { step = Number(b.getAttribute("data-go")); draw(); }));
    root.querySelector("#btn-prev")?.addEventListener("click", () => { step--; draw(); });
    root.querySelector("#btn-next")?.addEventListener("click", () => { step++; draw(); });
    root.querySelector("#btn-rand")?.addEventListener("click", () => { randomize(); draw(); });
    root.querySelector("#btn-load-save")?.addEventListener("click", async () => {
      const s = await callEngine<GameState>("load");
      if (s.careerStarted) { scene?.destroy(); window.removeEventListener("keydown", onKey); onReady(s); }
    });

    root.querySelectorAll("[data-row]").forEach((r) => r.addEventListener("mouseenter", () => { focusRow = Number(r.getAttribute("data-row")); }));
    root.querySelectorAll("[data-prev]").forEach((b) => b.addEventListener("click", () => { adj(b.getAttribute("data-prev")!, -1); draw(); }));
    root.querySelectorAll("[data-next]").forEach((b) => b.addEventListener("click", () => { adj(b.getAttribute("data-next")!, 1); draw(); }));
    root.querySelectorAll("[data-skin]").forEach((b) => b.addEventListener("click", () => { skin = Number(b.getAttribute("data-skin")); draw(); }));
    root.querySelectorAll("[data-hcol]").forEach((b) => b.addEventListener("click", () => { hairColor = Number(b.getAttribute("data-hcol")); draw(); }));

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
    root.querySelector("#btn-start")?.addEventListener("click", finishCareer);
  };
  draw();
}
