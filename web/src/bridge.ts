export interface LeagueOption {
  division: number;
  name: string;
}

export interface CountryOption {
  nationId: number;
  name: string;
  leagues: LeagueOption[];
}

export interface ClubOption {
  id: number;
  name: string;
  stadium: string;
  nationId: number;
  division: number;
  leagueName: string;
  colors: [string, string, string];
}

export interface GameState {
  careerStarted: boolean;
  language: string;
  manager: {
    name: string;
    nationality: string;
    age: number;
    style: string;
    gender: number;
    face: number;
    hair: number;
    clothes: number;
    created: boolean;
  };
  club?: {
    id: number;
    name: string;
    stadium: string;
    leagueName: string;
    countryName: string;
    cash: number;
    wageBill: number;
    coins: number;
    season: number;
    round: number;
    totalRounds: number;
    nextDate: string;
    nextOpponent: string;
    seasonFinished: boolean;
  };
  squad?: Array<{ id: number; name: string; rating: number; age: number; goals: number; form: number; pos: string }>;
  standings?: Array<{ team: number; name: string; played: number; won: number; drawn: number; lost: number; gf: number; ga: number; pts: number }>;
  market?: Array<{ id: number; name: string; club: string; rating: number; age: number; val: number; wage: number }>;
  lastResult?: {
    home: number; away: number; homeGoals: number; awayGoals: number;
    homeShots: number; awayShots: number; homeOnTarget: number; awayOnTarget: number; homePossession: number;
  };
  liveMatch?: LiveMatchState;
  negotiation?: NegotiationState;
}

export interface LiveMatchState {
  active: boolean;
  home: number;
  away: number;
  homeName: string;
  awayName: string;
  minute: number;
  half: number;
  homeGoals: number;
  awayGoals: number;
  homeShots: number;
  awayShots: number;
  homeOnTarget: number;
  awayOnTarget: number;
  homePossession: number;
  homeCorners: number;
  awayCorners: number;
  homeFouls: number;
  awayFouls: number;
  homeYellows: number;
  awayYellows: number;
  homeReds: number;
  awayReds: number;
  ballZone: number;
  ballChannel: number;
  possessionSide: number;
  subsUsed: number;
  lastAction: string;
  events: Array<{ minute: number; side: number; text: string }>;
}

export interface NegotiationState {
  active: boolean;
  playerId: number;
  playerName: string;
  clubName: string;
  rating: number;
  age: number;
  valuation: number;
  offeredFee: number;
  offeredWage: number;
  contractYears: number;
  squadRole: number;
  releaseClause: number;
  askingFee: number;
  askingWage: number;
  mood: number;
  round: number;
  status: string;
  agentMessage: string;
}

let nextReqId = 1;
const pending = new Map<number, (val: unknown) => void>();

if (typeof window !== "undefined") {
  (window as unknown as { __fcm26Resolve?: (id: number, data: unknown) => void }).__fcm26Resolve = (id, data) => {
    const resolve = pending.get(id);
    if (resolve) {
      pending.delete(id);
      resolve(data);
    }
  };
}

export function callEngine<T>(cmd: string, payload: Record<string, unknown> = {}): Promise<T> {
  const id = nextReqId++;
  return new Promise((resolve) => {
    pending.set(id, resolve as (val: unknown) => void);
    const handler = (window as unknown as { webkit?: { messageHandlers?: { fcm26?: { postMessage: (m: string) => void } } } })
      .webkit?.messageHandlers?.fcm26;
    if (handler) {
      handler.postMessage(`${id}\n${cmd}\n${JSON.stringify(payload)}`);
    } else {
      resolve({} as T);
    }
  });
}

export const fmtMoney = (n: number) => `£${Math.round(n).toLocaleString("pt-BR")}`;
export const assetUrl = (path: string) => `fcm26://assets/${path}`;
