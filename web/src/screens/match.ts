import { assetUrl, callEngine, GameState, LiveMatchState } from "../bridge";
import { Scene3D } from "../render3d";

let timer: number | null = null;
let playing = false;
let speedMs = 450;
let mode3d = false;
let scene3d: Scene3D | null = null;
const replayFrames: Array<{ minute: number; zone: number; channel: number }> = [];

function playAudio(file: string) {
  try { new Audio(assetUrl(`audio/${file}`)).play().catch(() => {}); } catch {}
}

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
        replayFrames.length = 0;
        lm = await callEngine<LiveMatchState>("startMatch");
        playAudio("whistle.wav");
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
          <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;">
            <span style="font-size:12px;color:var(--muted);">Visualização da Partida</span>
            <button id="btn-mode3d" class="btn">${mode3d ? "Modo 2D Tático" : "Modo 3D Estádio"}</button>
          </div>
          ${mode3d
            ? `<canvas id="match-3d" width="640" height="340" style="width:100%;height:340px;border-radius:8px;border:2px solid var(--border);"></canvas>`
            : `<div class="pitch"><div class="pitch-midline"></div><div class="pitch-circle"></div><div class="ball-dot" style="left:${ballX}%;top:${ballY}%;"></div></div>`}
          ${replayFrames.length > 1 ? `
            <div style="margin-top:8px;">
              <label>Replay 3D / Lances (${replayFrames.length} frames)</label>
              <input id="replay-scrub" type="range" min="0" max="${replayFrames.length - 1}" value="${replayFrames.length - 1}" />
            </div>` : ""}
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

    scene3d?.destroy();
    scene3d = null;
    if (mode3d) {
      const cv = view.querySelector("#match-3d") as HTMLCanvasElement | null;
      if (cv) {
        scene3d = new Scene3D(cv, 42, -8);
        scene3d.addObj("Pitch.obj", [0.12, 0.55, 0.22], 0, 0, 0, 0.6);
        scene3d.addObj("STD_PremierLeagueHigher_Stadium.obj", [0.45, 0.5, 0.6], 0, 0, 0, 0.6);
        scene3d.addObj("Ball_NFlight_L.obj", [1, 1, 1], (lm.ballZone - 1) * 10, 1.5, (lm.ballChannel - 1) * 6, 40);
      }
    }
    view.querySelector("#btn-mode3d")?.addEventListener("click", () => { mode3d = !mode3d; draw(); });
    view.querySelector("#replay-scrub")?.addEventListener("input", (e) => {
      const f = replayFrames[Number((e.target as HTMLInputElement).value)];
      if (f && scene3d) scene3d.setItemPos(2, (f.zone - 1) * 10, 1.5, (f.channel - 1) * 6);
    });
    const step = async (m: number) => {
      const prevGoals = (lm?.homeGoals ?? 0) + (lm?.awayGoals ?? 0);
      lm = await callEngine<LiveMatchState>("stepMatch", { minutes: m });
      replayFrames.push({ minute: lm.minute, zone: lm.ballZone, channel: lm.ballChannel });
      if (lm.homeGoals + lm.awayGoals > prevGoals) playAudio("crowd_cheer.wav");
      if (lm.half === 2 || lm.half === 4) { stopTimer(); playAudio("whistle.wav"); }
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
