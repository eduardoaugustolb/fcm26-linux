import { assetUrl, callEngine, fmtMoney, GameState } from "./bridge";
import { renderClubExtras } from "./screens/club";
import { renderHubTab, renderLeagueTab, renderSquadTab } from "./screens/hub";
import { renderMarketTab } from "./screens/market";
import { renderMatchTab } from "./screens/match";
import { renderNewGame } from "./screens/newGame";
import { renderOfficeTab } from "./screens/office";

type Tab = "hub" | "squad" | "league" | "match" | "market" | "academy" | "scouts" | "staff" |
  "facilities" | "finance" | "cups" | "calendar" | "inbox" | "settings";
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
    <header class="hud-top">
      <div class="hud-brand">
        <img src="${assetUrl("sprites/FCM26logo.png")}" alt="FCM26" />
        <div>
          <div style="font-family:var(--font-display);font-size:20px;letter-spacing:0.04em;">${c.name.toUpperCase()}</div>
          <div class="hud-tag">${c.leagueName} · ${c.countryName} · TEC. ${state.manager.name}</div>
        </div>
      </div>
      <div style="display:flex;align-items:center;gap:20px;font-family:var(--font-mono);font-size:12px;">
        <span>CAIXA <strong style="color:var(--green)">${fmtMoney(c.cash)}</strong></span>
        <span>RODADA <strong>${c.round}/${c.totalRounds}</strong></span>
        <span>PRÓX <strong style="color:var(--accent)">${c.nextOpponent}</strong></span>
        <button id="btn-save" class="g-btn">Salvar</button>
      </div>
    </header>
    <div class="game-shell">
      <aside class="rail">
        ${([
          ["hub", "Início"], ["squad", "Elenco & Tática"], ["match", "Dia de Jogo"],
          ["league", "Classificação"], ["cups", "Copas"], ["calendar", "Calendário"],
          ["market", "Mercado"], ["scouts", "Olheiros"], ["academy", "Academia Base"],
          ["staff", "Comissão"], ["facilities", "Instalações"], ["finance", "Diretoria"],
          ["inbox", "Imprensa & Caixa"], ["settings", "Ajustes"],
        ] as Array<[Tab, string]>).map(([id, label]) =>
          `<button class="rail-btn ${currentTab === id ? "active" : ""}" data-tab="${id}">${label}</button>`
        ).join("")}
      </aside>
      <main id="view" class="viewport anim-in"></main>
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
  const onUpdate = (next: GameState) => { state = next; render(); };
  if (currentTab === "hub") {
    renderHubTab(view, state, () => { currentTab = "match"; render(); }, onUpdate);
  } else if (currentTab === "squad") {
    renderSquadTab(view, state, onUpdate);
  } else if (currentTab === "league") {
    renderLeagueTab(view, state);
  } else if (currentTab === "match") {
    renderMatchTab(view, state, (next) => { state = next; currentTab = "hub"; render(); });
  } else if (currentTab === "market") {
    renderMarketTab(view, state, refresh);
  } else if (currentTab === "academy" || currentTab === "scouts" || currentTab === "staff" || currentTab === "facilities") {
    renderClubExtras(view, currentTab, refresh);
  } else {
    renderOfficeTab(view, currentTab as "finance" | "cups" | "calendar" | "inbox" | "settings", state, onUpdate);
  }
}

refresh();
