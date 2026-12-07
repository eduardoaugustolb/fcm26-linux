import { callEngine, GameState, LiveMatchState } from "../bridge";

let timer: number | null = null;
let playing = false;
let speedMs = 450;

function stopTimer() {
  if (timer !== null) {
    window.clearInterval(timer);
    timer = null;
  }
  playing = false;
}

export function renderMatchTab(view: HTMLElement, state: GameState, onFinished: (s: GameState) => void) {
  let lm: LiveMatchState | undefined = state.liveMatch;
  const squad = state.squad ?? [];

  const draw = () => {
    if (!lm || !lm.active) {
      stopTimer();
      view.innerHTML = `
        <div class="card" style="max-width:640px;margin:20px auto;text-align:center;">
          <h2>Dia de Jogo — ${state.club?.leagueName ?? ""}</h2>
          <p style="margin:10px 0;font-size:18px;"><strong>${state.club?.name}</strong> vs <strong>${state.club?.nextOpponent}</strong></p>
          <p style="color:var(--muted);margin-bottom:18px;">${state.club?.stadium} · ${state.club?.nextDate}</p>
          <button id="btn-kickoff" class="btn btn-green" style="padding:12px 28px;font-size:16px;">Iniciar Partida Ao Vivo</button>
        </div>
      `;
      view.querySelector("#btn-kickoff")?.addEventListener("click", async () => {
        lm = await callEngine<LiveMatchState>("startMatch");
        draw();
      });
      return;
    }

    const ballX = lm.ballZone === 0 ? 18 : lm.ballZone === 1 ? 50 : 82;
    const ballY = lm.ballChannel === 0 ? 22 : lm.ballChannel === 1 ? 50 : 78;
    const phaseLabel = lm.half === 1 ? "1º Tempo" : lm.half === 2 ? "Intervalo" : lm.half === 3 ? "2º Tempo" : "Fim de Jogo";

    view.innerHTML = `
      <div class="card" style="margin-bottom:14px;">
        <div style="display:flex;justify-content:space-between;align-items:center;">
          <div style="font-size:18px;"><strong>${lm.homeName}</strong></div>
          <div style="text-align:center;">
            <span class="badge">${phaseLabel} · ${lm.minute}'</span>
            <div style="font-size:28px;font-weight:800;">${lm.homeGoals} x ${lm.awayGoals}</div>
          </div>
          <div style="font-size:18px;"><strong>${lm.awayName}</strong></div>
        </div>
        <div style="text-align:center;color:var(--amber);margin-top:6px;font-size:13px;">${lm.lastAction}</div>
      </div>

      <div class="grid-2">
        <div class="card">
          <div class="pitch">
            <div class="pitch-midline"></div>
            <div class="pitch-circle"></div>
            <div class="ball-dot" style="left:${ballX}%;top:${ballY}%;"></div>
          </div>
          <div style="display:flex;gap:8px;justify-content:center;margin-top:12px;flex-wrap:wrap;">
            ${lm.half === 2
              ? `<button id="btn-resume" class="btn btn-green">Iniciar 2º Tempo</button>`
              : lm.half === 4
              ? `<button id="btn-finish" class="btn btn-primary">Concluir Partida</button>`
              : `
                <button id="btn-toggle" class="btn btn-green">${playing ? "Pausar" : "Play"}</button>
                <button id="btn-step1" class="btn">+1 min</button>
                <button id="btn-step5" class="btn">+5 min</button>
                <button id="btn-speed" class="btn">Vel: ${speedMs === 450 ? "1x" : speedMs === 200 ? "2x" : "5x"}</button>
              `}
          </div>
          <div style="margin-top:12px;border-top:1px solid var(--border);padding-top:10px;">
            <div style="font-size:12px;color:var(--muted);margin-bottom:6px;">Substituição (${lm.subsUsed}/5)</div>
            <div style="display:flex;gap:6px;">
              <select id="sub-out">${squad.slice(0, 11).map((p) => `<option value="${p.id}">Sai: ${p.name} (${p.pos})</option>`).join("")}</select>
              <select id="sub-in">${squad.slice(11).map((p) => `<option value="${p.id}">Entra: ${p.name} (${p.pos})</option>`).join("")}</select>
              <button id="btn-sub" class="btn">Trocar</button>
            </div>
          </div>
        </div>

        <div class="card">
          <h3>Estatísticas & Lances</h3>
          <table style="margin-bottom:12px;">
            <tbody>
              <tr><td>${lm.homeShots} (${lm.homeOnTarget})</td><td style="text-align:center;color:var(--muted)">Chutes (Alvo)</td><td style="text-align:right">${lm.awayShots} (${lm.awayOnTarget})</td></tr>
              <tr><td>${lm.homePossession}%</td><td style="text-align:center;color:var(--muted)">Posse</td><td style="text-align:right">${100 - lm.homePossession}%</td></tr>
              <tr><td>${lm.homeCorners}</td><td style="text-align:center;color:var(--muted)">Escanteios</td><td style="text-align:right">${lm.awayCorners}</td></tr>
              <tr><td>${lm.homeFouls}</td><td style="text-align:center;color:var(--muted)">Faltas</td><td style="text-align:right">${lm.awayFouls}</td></tr>
              <tr><td>${lm.homeYellows}/${lm.homeReds}</td><td style="text-align:center;color:var(--muted)">Cartões (A/V)</td><td style="text-align:right">${lm.awayYellows}/${lm.awayReds}</td></tr>
            </tbody>
          </table>
          <div style="max-height:170px;overflow-y:auto;font-size:12px;display:flex;flex-direction:column-reverse;gap:4px;">
            ${lm.events.map((e) => `<div><span class="badge">${e.minute}'</span> ${e.text}</div>`).join("")}
          </div>
        </div>
      </div>
    `;

    const step = async (m: number) => {
      lm = await callEngine<LiveMatchState>("stepMatch", { minutes: m });
      if (lm.half === 2 || lm.half === 4) stopTimer();
      draw();
    };
    view.querySelector("#btn-step1")?.addEventListener("click", () => step(1));
    view.querySelector("#btn-step5")?.addEventListener("click", () => step(5));
    view.querySelector("#btn-toggle")?.addEventListener("click", () => {
      if (playing) { stopTimer(); draw(); return; }
      playing = true;
      timer = window.setInterval(() => step(1), speedMs);
      draw();
    });
    view.querySelector("#btn-speed")?.addEventListener("click", () => {
      speedMs = speedMs === 450 ? 200 : speedMs === 200 ? 80 : 450;
      if (playing) {
        stopTimer();
        playing = true;
        timer = window.setInterval(() => step(1), speedMs);
      }
      draw();
    });
    view.querySelector("#btn-resume")?.addEventListener("click", async () => {
      lm = await callEngine<LiveMatchState>("resumeSecondHalf");
      draw();
    });
    view.querySelector("#btn-sub")?.addEventListener("click", async () => {
      const outId = Number((view.querySelector("#sub-out") as HTMLSelectElement).value);
      const inId = Number((view.querySelector("#sub-in") as HTMLSelectElement).value);
      lm = await callEngine<LiveMatchState>("makeSub", { outId, inId });
      draw();
    });
    view.querySelector("#btn-finish")?.addEventListener("click", async () => {
      stopTimer();
      onFinished(await callEngine<GameState>("finishMatch"));
    });
  };
  draw();
}
