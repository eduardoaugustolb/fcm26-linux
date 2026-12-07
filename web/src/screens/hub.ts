import { assetUrl, callEngine, fmtMoney, GameState } from "../bridge";

export function renderHubTab(view: HTMLElement, state: GameState, onMatch: () => void, onUpdate: (s: GameState) => void) {
  const c = state.club!;
  const lr = state.lastResult;
  const f = String(((state.manager.face - 1) % 16) + 1).padStart(3, "0");
  const faceImg = state.manager.gender === 1
    ? `sprites/Avatar_Female_AFace_${String((state.manager.face - 1) % 8).padStart(2, "0")}.png`
    : `sprites/Avatar_Male_AFace_${f}.png`;

  view.innerHTML = `
    <div class="split-3" style="margin-bottom:20px;">
      <div class="panel panel-accent" style="display:flex; gap:14px; align-items:center;">
        <img src="${assetUrl(faceImg)}" style="width:64px;height:64px;background:#101114;object-fit:contain;border:1px solid var(--divider);" />
        <div>
          <h3>${state.manager.name}</h3>
          <div style="color:var(--muted);font-size:12px;">${state.manager.style} · ${state.manager.nationality} · ${state.manager.age} anos</div>
          <div style="margin-top:6px;"><span class="tag">${c.leagueName}</span></div>
        </div>
      </div>
      <div class="panel">
        <h3>Finanças &amp; Temporada</h3>
        <div>Saldo: <strong style="color:var(--green)">${fmtMoney(c.cash)}</strong></div>
        <div style="color:var(--muted);font-size:12px;">Folha: ${fmtMoney(c.wageBill)}/sem · Temporada ${c.season}</div>
        <div style="display:flex;gap:8px;margin-top:12px;">
          <button id="btn-train" class="g-btn">Treinar Semana</button>
          <button id="btn-rest" class="g-btn">Descansar</button>
        </div>
      </div>
      <div class="panel panel-accent">
        <h3>Próximo Confronto</h3>
        ${c.seasonFinished
          ? `<p>Temporada encerrada!</p><button id="btn-new-season" class="g-btn g-btn-accent" style="margin-top:10px;">Iniciar Nova Temporada</button>`
          : `<p style="font-family:var(--font-display);font-size:22px;">${c.nextOpponent.toUpperCase()}</p>
             <div style="color:var(--muted);font-size:12px;">Rodada ${c.round}/${c.totalRounds} · ${c.nextDate}</div>
             <button id="btn-play-match" class="g-btn g-btn-green" style="margin-top:12px;width:100%;">Ir para Partida (Ao Vivo)</button>`}
      </div>
    </div>
    ${lr && lr.home >= 0 ? `
      <div class="panel">
        <h3>Última Partida — Telemetria</h3>
        <div class="split-3" style="text-align:center;">
          <div><div class="selector-label">Placar</div><strong style="font-family:var(--font-display);font-size:28px;">${lr.homeGoals} x ${lr.awayGoals}</strong></div>
          <div><div class="selector-label">Chutes (No Alvo)</div><strong style="font-family:var(--font-mono);">${lr.homeShots} (${lr.homeOnTarget}) — ${lr.awayShots} (${lr.awayOnTarget})</strong></div>
          <div><div class="selector-label">Posse de Bola</div><strong style="font-family:var(--font-mono);color:var(--accent);">${lr.homePossession}% — ${100 - lr.homePossession}%</strong></div>
        </div>
      </div>` : ""}
  `;

  view.querySelector("#btn-play-match")?.addEventListener("click", onMatch);
  view.querySelector("#btn-train")?.addEventListener("click", async () => onUpdate(await callEngine<GameState>("setTraining", { focus: 0 })));
  view.querySelector("#btn-rest")?.addEventListener("click", async () => onUpdate(await callEngine<GameState>("restSquad")));
  view.querySelector("#btn-new-season")?.addEventListener("click", async () => onUpdate(await callEngine<GameState>("newSeason")));
}

export function renderSquadTab(view: HTMLElement, state: GameState, onUpdate: (s: GameState) => void) {
  const squad = state.squad ?? [];
  view.innerHTML = `
    <div class="split-2" style="margin-bottom:20px;">
      <div class="panel panel-accent">
        <h3>Tática da Equipe</h3>
        <div class="split-3" style="gap:10px;">
          <div><label class="selector-label">Mentalidade (1-20)</label><input id="tac-ment" class="g-input" type="number" min="1" max="20" value="10" /></div>
          <div><label class="selector-label">Pressão (1-20)</label><input id="tac-press" class="g-input" type="number" min="1" max="20" value="10" /></div>
          <div><label class="selector-label">Ritmo (1-20)</label><input id="tac-tempo" class="g-input" type="number" min="1" max="20" value="10" /></div>
        </div>
        <button id="btn-save-tactics" class="g-btn g-btn-accent" style="margin-top:12px;">Aplicar Tática</button>
      </div>
      <div class="panel">
        <h3>Elenco (${squad.length} jogadores)</h3>
        <p style="color:var(--muted);font-size:13px;">Gerencie contratos, forma física e lista de transferências.</p>
      </div>
    </div>
    <div class="panel">
      <table>
        <thead><tr><th>Pos</th><th>Jogador</th><th>Idade</th><th>OVR</th><th>Forma</th><th>Gols</th><th>Ações</th></tr></thead>
        <tbody>
          ${squad.map((p) => `
            <tr>
              <td><span class="tag">${p.pos}</span></td>
              <td><strong>${p.name}</strong></td>
              <td>${p.age}</td>
              <td><strong style="color:var(--accent)">${p.rating}</strong></td>
              <td>${p.form}%</td>
              <td>${p.goals}</td>
              <td style="display:flex;gap:6px;">
                <button class="g-btn" data-renew="${p.id}">Renovar</button>
                <button class="g-btn" data-list="${p.id}">Vender</button>
              </td>
            </tr>`).join("")}
        </tbody>
      </table>
    </div>
  `;

  view.querySelector("#btn-save-tactics")?.addEventListener("click", async () => {
    const mentality = Number((view.querySelector("#tac-ment") as HTMLInputElement).value) || 10;
    const pressing = Number((view.querySelector("#tac-press") as HTMLInputElement).value) || 10;
    const tempo = Number((view.querySelector("#tac-tempo") as HTMLInputElement).value) || 10;
    onUpdate(await callEngine<GameState>("setTactics", { mentality, pressing, tempo }));
  });
  view.querySelectorAll("[data-list]").forEach((el) => {
    el.addEventListener("click", async () => onUpdate(await callEngine<GameState>("listPlayer", { playerId: Number(el.getAttribute("data-list")) })));
  });
  view.querySelectorAll("[data-renew]").forEach((el) => {
    el.addEventListener("click", async () => onUpdate(await callEngine<GameState>("renewContract", { playerId: Number(el.getAttribute("data-renew")), years: 3, wage: 200000 })));
  });
}

export function renderLeagueTab(view: HTMLElement, state: GameState) {
  const rows = state.standings ?? [];
  const myClub = state.club?.name ?? "";
  view.innerHTML = `
    <div class="panel panel-accent">
      <h2>${state.club?.leagueName ?? "Liga"} — Classificação</h2>
      <table>
        <thead><tr><th>#</th><th>Clube</th><th>J</th><th>V</th><th>E</th><th>D</th><th>GP</th><th>GC</th><th>SG</th><th>Pts</th></tr></thead>
        <tbody>
          ${rows.map((r, i) => `
            <tr style="background:${r.name === myClub ? "var(--accent-dim)" : "transparent"}">
              <td>${i + 1}</td>
              <td><strong>${r.name}</strong></td>
              <td>${r.played}</td><td>${r.won}</td><td>${r.drawn}</td><td>${r.lost}</td>
              <td>${r.gf}</td><td>${r.ga}</td><td>${r.gf - r.ga}</td><td><strong style="color:var(--accent)">${r.pts}</strong></td>
            </tr>`).join("")}
        </tbody>
      </table>
    </div>
  `;
}
