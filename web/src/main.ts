import { assetUrl, callEngine, fmtMoney, GameState } from "./bridge";
import { renderNewGame } from "./screens/newGame";

type Tab = "hub" | "squad" | "league" | "match" | "market";
let currentTab: Tab = "hub";
let state: GameState = { careerStarted: false, language: "pt", manager: { name: "", nationality: "", age: 35, style: "", gender: 0, face: 0, hair: 0, clothes: 0, created: false } };

const app = document.getElementById("app")!;

async function refresh() {
  state = await callEngine<GameState>("getState");
  render();
}

function render() {
  if (!state.careerStarted || !state.club) {
    renderNewGame(app, (next) => {
      state = next;
      currentTab = "hub";
      render();
    });
    return;
  }
  const c = state.club;
  app.innerHTML = `
    <header class="topbar">
      <div class="topbar-brand">
        <img src="${assetUrl("sprites/FCM26logo.png")}" alt="FCM26" />
        <div>
          <strong>${c.name}</strong>
          <div style="font-size:12px;color:var(--muted)">${c.leagueName} (${c.countryName}) · Técnico: ${state.manager.name}</div>
        </div>
      </div>
      <div class="topbar-stats">
        <span>Caixa: <strong>${fmtMoney(c.cash)}</strong></span>
        <span>Rodada: <strong>${c.round}/${c.totalRounds}</strong></span>
        <span>Próx: <strong>${c.nextOpponent}</strong></span>
        <button id="btn-save" class="btn">Salvar</button>
      </div>
    </header>
    <div class="shell">
      <aside class="sidebar">
        <button class="nav-btn ${currentTab === "hub" ? "active" : ""}" data-tab="hub">Início</button>
        <button class="nav-btn ${currentTab === "squad" ? "active" : ""}" data-tab="squad">Elenco</button>
        <button class="nav-btn ${currentTab === "league" ? "active" : ""}" data-tab="league">Classificação</button>
        <button class="nav-btn ${currentTab === "match" ? "active" : ""}" data-tab="match">Jogar Partida</button>
        <button class="nav-btn ${currentTab === "market" ? "active" : ""}" data-tab="market">Mercado</button>
      </aside>
      <main id="view" class="main"></main>
    </div>
  `;
  app.querySelectorAll("[data-tab]").forEach((el) => {
    el.addEventListener("click", () => {
      currentTab = el.getAttribute("data-tab") as Tab;
      render();
    });
  });
  app.querySelector("#btn-save")?.addEventListener("click", () => callEngine("save"));

  const view = document.getElementById("view")!;
  if (currentTab === "hub") {
    view.innerHTML = `
      <div class="grid-3">
        <div class="card"><h3>Clube</h3><p>${c.name}</p><p style="color:var(--muted)">${c.stadium}</p></div>
        <div class="card"><h3>Liga</h3><p>${c.leagueName}</p><p style="color:var(--muted)">Temporada ${c.season}</p></div>
        <div class="card"><h3>Próximo Jogo</h3><p>${c.nextOpponent}</p><button id="go-match" class="btn btn-green" style="margin-top:10px;">Ir para Partida</button></div>
      </div>
    `;
    view.querySelector("#go-match")?.addEventListener("click", () => { currentTab = "match"; render(); });
  } else {
    view.innerHTML = `<div class="card"><p>Aba ${currentTab} pronta para integração.</p></div>`;
  }
}

refresh();
