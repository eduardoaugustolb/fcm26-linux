import { callEngine, GameState } from "../bridge";
import { ExtrasData } from "./club";

export async function renderOfficeTab(
  view: HTMLElement,
  sub: "finance" | "cups" | "calendar" | "inbox" | "settings",
  state: GameState,
  onUpdate: (s: GameState) => void,
) {
  let ex = await callEngine<ExtrasData>("getExtras");

  const draw = () => {
    if (sub === "finance") {
      view.innerHTML = `
        <div class="split-2">
          <div class="panel panel-accent">
            <h2>Diretoria &amp; Metas</h2>
            ${ex.board.map((b) => `<p style="margin-bottom:6px;font-size:13px;">• ${b}</p>`).join("") || "<p>Sem metas pendentes.</p>"}
          </div>
          <div class="panel">
            <h2>Patrocínios</h2>
            ${ex.sponsors.map((s) => `<p style="margin-bottom:6px;font-size:13px;">• ${s}</p>`).join("") || "<p>Nenhum patrocinador ativo.</p>"}
          </div>
        </div>`;
    } else if (sub === "cups") {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Copas Continentais &amp; Nacionais</h2>
          <table>
            <thead><tr><th>Competição</th><th>Participação</th><th>Ação</th></tr></thead>
            <tbody>
              ${ex.cups.map((c, i) => `
                <tr>
                  <td><strong>${c.name}</strong></td>
                  <td>${c.inCup ? '<span class="tag">Disputando</span>' : '<span style="color:var(--muted)">Fora</span>'}</td>
                  <td>${c.inCup ? `<button class="g-btn g-btn-accent" data-cup="${i}">Simular Rodada</button>` : "-"}</td>
                </tr>`).join("")}
            </tbody>
          </table>
        </div>`;
      view.querySelectorAll("[data-cup]").forEach((b) => {
        b.addEventListener("click", async () => {
          ex = await callEngine<ExtrasData>("playCupRound", { cup: Number(b.getAttribute("data-cup")) });
          draw();
        });
      });
    } else if (sub === "calendar") {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Calendário da Temporada</h2>
          <table>
            <thead><tr><th>Rodada</th><th>Data</th><th>Descrição</th></tr></thead>
            <tbody>
              ${ex.calendar.map((c) => `<tr><td>${c.round}</td><td>${c.date}</td><td>${c.label}</td></tr>`).join("")}
            </tbody>
          </table>
        </div>`;
    } else if (sub === "inbox") {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Caixa de Entrada &amp; Imprensa</h2>
          <div style="display:flex;gap:8px;margin-bottom:14px;flex-wrap:wrap;">
            <button class="g-btn" data-press="0">Coletiva: Confiante</button>
            <button class="g-btn" data-press="1">Coletiva: Cauteloso</button>
            <button class="g-btn" data-talk="0">Palestra: Exigir Mais</button>
            <button class="g-btn" data-talk="1">Palestra: Elogiar</button>
          </div>
          <div id="press-reply" style="color:var(--green);margin-bottom:12px;font-size:13px;"></div>
          ${ex.inbox.map((m) => `
            <div style="border-top:1px solid var(--divider);padding:10px 0;">
              <div style="display:flex;justify-content:space-between;font-size:12px;color:var(--muted);">
                <span>${m.sender}</span><span>Semana ${m.week}</span>
              </div>
              <strong>${m.subject}</strong>
              <p style="font-size:13px;color:var(--muted);margin-top:4px;">${m.body}</p>
            </div>`).join("")}
        </div>`;
      view.querySelectorAll("[data-press]").forEach((b) => {
        b.addEventListener("click", async () => {
          const r = await callEngine<{ reply: string }>("pressAnswer", { tone: Number(b.getAttribute("data-press")) });
          view.querySelector("#press-reply")!.textContent = r.reply;
        });
      });
      view.querySelectorAll("[data-talk]").forEach((b) => {
        b.addEventListener("click", async () => {
          const r = await callEngine<{ reply: string }>("teamTalk", { moment: 0, option: Number(b.getAttribute("data-talk")) });
          view.querySelector("#press-reply")!.textContent = r.reply;
        });
      });
    } else {
      view.innerHTML = `
        <div class="split-2">
          <div class="panel panel-accent">
            <h2>Configurações &amp; Base de Dados</h2>
            <p style="margin-bottom:10px;">Dataset atual: <strong>${ex.dataset}</strong></p>
            <div style="display:flex;gap:8px;margin-bottom:14px;">
              <button id="btn-ds1" class="g-btn">Usar DataSet1</button>
              <button id="btn-ds2" class="g-btn">Usar DataSet2</button>
            </div>
            <label class="selector-label">Idioma</label>
            <div style="display:flex;gap:6px;flex-wrap:wrap;">
              ${[["pt", "Português"], ["en", "English"], ["es", "Español"], ["fr", "Français"], ["de", "Deutsch"], ["it", "Italiano"]]
                .map(([code, lbl]) => `<button class="g-btn ${state.language === code ? "g-btn-accent" : ""}" data-lang="${code}">${lbl}</button>`).join("")}
            </div>
          </div>
          <div class="panel">
            <h2>Depósito Local (Desbloqueio Offline)</h2>
            <div style="display:grid;gap:8px;">
              ${ex.vault.map((v) => `<button class="g-btn" data-sku="${v.sku}">Resgatar: ${v.name}</button>`).join("")}
            </div>
          </div>
        </div>`;
      view.querySelector("#btn-ds1")?.addEventListener("click", async () => onUpdate(await callEngine<GameState>("switchDataset", { choice: 0 })));
      view.querySelector("#btn-ds2")?.addEventListener("click", async () => onUpdate(await callEngine<GameState>("switchDataset", { choice: 1 })));
      view.querySelectorAll("[data-lang]").forEach((b) => {
        b.addEventListener("click", async () => onUpdate(await callEngine<GameState>("setLanguage", { code: b.getAttribute("data-lang") })));
      });
      view.querySelectorAll("[data-sku]").forEach((b) => {
        b.addEventListener("click", async () => onUpdate(await callEngine<GameState>("grantVaultItem", { sku: b.getAttribute("data-sku") })));
      });
    }
  };
  draw();
}
