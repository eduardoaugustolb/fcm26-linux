import { callEngine, fmtMoney } from "../bridge";

export interface ExtrasData {
  academy: Array<{ id: number; name: string; age: number; rating: number; potential: number; pos: string }>;
  scouts: Array<{ id: number; name: string; club: string; rating: number; age: number; pos: string; knowledge: number }>;
  staff: Array<{ name: string; skill: number; wage: number }>;
  facilities: Array<{ id: number; name: string; level: number; cond: number; cost: number }>;
  sponsors: string[];
  board: string[];
  inbox: Array<{ sender: string; subject: string; body: string; week: number }>;
  calendar: Array<{ round: number; date: string; label: string }>;
  cups: Array<{ name: string; inCup: boolean }>;
  vault: Array<{ sku: string; name: string }>;
  dataset: string;
  cash: number;
}

export async function renderClubExtras(view: HTMLElement, sub: "academy" | "scouts" | "staff" | "facilities", onRefresh: () => void) {
  let ex = await callEngine<ExtrasData>("getExtras");

  const draw = () => {
    if (sub === "academy") {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Academia de Base (${ex.academy.length} jovens)</h2>
          <table>
            <thead><tr><th>Pos</th><th>Jogador</th><th>Idade</th><th>OVR</th><th>Potencial</th><th></th></tr></thead>
            <tbody>
              ${ex.academy.map((y) => `
                <tr>
                  <td><span class="tag">${y.pos}</span></td>
                  <td><strong>${y.name}</strong></td>
                  <td>${y.age}</td><td>${y.rating}</td><td><strong style="color:var(--accent)">${y.potential}</strong></td>
                  <td><button class="g-btn g-btn-green" data-promote="${y.id}">Promover</button></td>
                </tr>`).join("")}
            </tbody>
          </table>
        </div>`;
      view.querySelectorAll("[data-promote]").forEach((b) => {
        b.addEventListener("click", async () => {
          ex = await callEngine<ExtrasData>("promoteYouth", { id: Number(b.getAttribute("data-promote")) });
          onRefresh();
        });
      });
    } else if (sub === "scouts") {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Central de Olheiros</h2>
          <table>
            <thead><tr><th>Pos</th><th>Jogador</th><th>Clube</th><th>Idade</th><th>OVR</th><th>Conhecimento</th></tr></thead>
            <tbody>
              ${ex.scouts.map((s) => `
                <tr>
                  <td><span class="tag">${s.pos}</span></td>
                  <td><strong>${s.name}</strong></td>
                  <td style="color:var(--muted)">${s.club}</td>
                  <td>${s.age}</td><td><strong style="color:var(--accent)">${s.rating}</strong></td><td>${s.knowledge}%</td>
                </tr>`).join("")}
            </tbody>
          </table>
        </div>`;
    } else if (sub === "staff") {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Comissão Técnica</h2>
          <table>
            <thead><tr><th>Nome</th><th>Habilidade</th><th>Salário Anual</th></tr></thead>
            <tbody>
              ${ex.staff.map((m) => `<tr><td><strong>${m.name}</strong></td><td>${m.skill}/20</td><td>${fmtMoney(m.wage)}</td></tr>`).join("")}
            </tbody>
          </table>
        </div>`;
    } else {
      view.innerHTML = `
        <div class="panel panel-accent">
          <h2>Instalações do Clube (Saldo: ${fmtMoney(ex.cash)})</h2>
          <table>
            <thead><tr><th>Instalação</th><th>Nível</th><th>Condição</th><th>Custo Upgrade</th><th></th></tr></thead>
            <tbody>
              ${ex.facilities.map((f) => `
                <tr>
                  <td><strong>${f.name}</strong></td>
                  <td>Nível ${f.level}/20</td>
                  <td>${f.cond}%</td>
                  <td>${fmtMoney(f.cost)}</td>
                  <td><button class="g-btn g-btn-accent" data-up="${f.id}">Melhorar +1</button></td>
                </tr>`).join("")}
            </tbody>
          </table>
        </div>`;
      view.querySelectorAll("[data-up]").forEach((b) => {
        b.addEventListener("click", async () => {
          ex = await callEngine<ExtrasData>("upgradeFacility", { id: Number(b.getAttribute("data-up")) });
          draw();
        });
      });
    }
  };
  draw();
}
