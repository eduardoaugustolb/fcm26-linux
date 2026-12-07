import { callEngine, fmtMoney, GameState, NegotiationState } from "../bridge";

export function renderMarketTab(view: HTMLElement, state: GameState, onRefresh: () => void) {
  let neg: NegotiationState | undefined = state.negotiation?.active ? state.negotiation : undefined;
  let search = "";

  const draw = () => {
    if (neg) {
      const done = neg.status === "accepted" || neg.status === "rejected";
      view.innerHTML = `
        <div class="card" style="max-width:760px;margin:0 auto;">
          <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;">
            <div>
              <h2>Negociação — ${neg.playerName}</h2>
              <div style="color:var(--muted);font-size:13px;">${neg.clubName || "Sem clube"} · OVR ${neg.rating} · ${neg.age} anos · Valor: ${fmtMoney(neg.valuation)}</div>
            </div>
            <button id="btn-back" class="btn">Voltar ao Mercado</button>
          </div>

          <div style="background:#0b1324;border:1px solid var(--border);border-radius:10px;padding:12px;margin-bottom:14px;">
            <div style="display:flex;justify-content:space-between;font-size:12px;color:var(--muted);margin-bottom:6px;">
              <span>Humor do Agente: <strong style="color:${neg.mood > 50 ? "var(--green)" : "var(--amber)"}">${neg.mood}%</strong></span>
              <span>Rodada ${neg.round}/5 · Status: <strong>${neg.status}</strong></span>
            </div>
            <p style="font-size:14px;">"${neg.agentMessage}"</p>
          </div>

          <div class="grid-2" style="gap:12px;margin-bottom:14px;">
            <div>
              <label>Taxa de Transferência (Pedido: ${fmtMoney(neg.askingFee)})</label>
              <input id="neg-fee" type="number" min="0" step="50000" value="${neg.offeredFee}" ${done ? "disabled" : ""} />
            </div>
            <div>
              <label>Salário Anual (Pedido: ${fmtMoney(neg.askingWage)})</label>
              <input id="neg-wage" type="number" min="10000" step="10000" value="${neg.offeredWage}" ${done ? "disabled" : ""} />
            </div>
            <div>
              <label>Duração do Contrato</label>
              <div style="display:flex;gap:6px;">
                ${[1, 2, 3, 4, 5].map((y) => `<button class="btn ${y === neg!.contractYears ? "btn-primary" : ""}" data-years="${y}" ${done ? "disabled" : ""}>${y}a</button>`).join("")}
              </div>
            </div>
            <div>
              <label>Papel no Elenco</label>
              <div style="display:flex;gap:6px;flex-wrap:wrap;">
                ${[["0", "Titular Abs."], ["1", "Principal"], ["2", "Rotação"], ["3", "Promessa"]].map(([v, lbl]) =>
                  `<button class="btn ${String(neg!.squadRole) === v ? "btn-primary" : ""}" data-role="${v}" ${done ? "disabled" : ""}>${lbl}</button>`
                ).join("")}
              </div>
            </div>
            <div>
              <label>Multa Rescisória</label>
              <input id="neg-clause" type="number" min="0" step="100000" value="${neg.releaseClause}" ${done ? "disabled" : ""} />
            </div>
            <div>
              <label>Seu Caixa Disponível</label>
              <div style="padding:9px 12px;background:#0b1324;border-radius:8px;border:1px solid var(--border);"><strong>${fmtMoney(state.club?.cash ?? 0)}</strong></div>
            </div>
          </div>

          ${done
            ? `<button id="btn-done" class="btn btn-primary" style="width:100%;">Concluir</button>`
            : `<button id="btn-offer" class="btn btn-green" style="width:100%;padding:12px;">Enviar Proposta</button>`}
        </div>
      `;
      view.querySelector("#btn-back")?.addEventListener("click", () => { neg = undefined; onRefresh(); });
      view.querySelector("#btn-done")?.addEventListener("click", () => { neg = undefined; onRefresh(); });
      view.querySelectorAll("[data-years]").forEach((b) => {
        b.addEventListener("click", () => { neg!.contractYears = Number(b.getAttribute("data-years")); draw(); });
      });
      view.querySelectorAll("[data-role]").forEach((b) => {
        b.addEventListener("click", () => { neg!.squadRole = Number(b.getAttribute("data-role")); draw(); });
      });
      view.querySelector("#btn-offer")?.addEventListener("click", async () => {
        const fee = Number((view.querySelector("#neg-fee") as HTMLInputElement).value) || 0;
        const wage = Number((view.querySelector("#neg-wage") as HTMLInputElement).value) || 0;
        const releaseClause = Number((view.querySelector("#neg-clause") as HTMLInputElement).value) || 0;
        neg = await callEngine<NegotiationState>("submitOffer", {
          fee, wage, years: neg!.contractYears, squadRole: neg!.squadRole, releaseClause,
        });
        draw();
      });
      return;
    }

    const list = (state.market ?? []).filter((p) => p.name.toLowerCase().includes(search.toLowerCase()));
    view.innerHTML = `
      <div class="card">
        <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;">
          <h2>Mercado de Transferências</h2>
          <input id="mkt-search" placeholder="Buscar jogador..." value="${search}" style="max-width:260px;" />
        </div>
        <table>
          <thead><tr><th>Jogador</th><th>Clube</th><th>Idade</th><th>OVR</th><th>Valor</th><th>Salário</th><th></th></tr></thead>
          <tbody>
            ${list.map((p) => `
              <tr>
                <td><strong>${p.name}</strong></td>
                <td style="color:var(--muted)">${p.club || "Livre"}</td>
                <td>${p.age}</td>
                <td><strong>${p.rating}</strong></td>
                <td>${fmtMoney(p.val)}</td>
                <td>${fmtMoney(p.wage)}</td>
                <td><button class="btn btn-primary" data-neg="${p.id}">Negociar</button></td>
              </tr>`).join("")}
          </tbody>
        </table>
      </div>
    `;
    const input = view.querySelector("#mkt-search") as HTMLInputElement;
    input?.addEventListener("input", () => { search = input.value; draw(); });
    view.querySelectorAll("[data-neg]").forEach((btn) => {
      btn.addEventListener("click", async () => {
        neg = await callEngine<NegotiationState>("startNegotiation", { playerId: Number(btn.getAttribute("data-neg")) });
        draw();
      });
    });
  };
  draw();
}
