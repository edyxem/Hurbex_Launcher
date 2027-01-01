// "Something changed for them": asks the database who must be warned, then the hub warns those who
// have Hurbex open. Done after the answer to the player; should it fail, the others see the change
// at their next question.
import type { Env } from '../env.ts';
import { hubOf, type News } from '../live/Hub.ts';
import { asServer } from './supabase.ts';

export type Warned = { ask: string; about: object }; // a function of …_live.sql or …_live_chat.sql

export const whoToWarn = (env: Env, { ask, about }: Warned) => asServer<string[]>(env, ask, about).catch(() => []);

export async function warn(env: Env, what: News['what'], players: string[]): Promise<void> {
    if (players.length > 0) await hubOf(env).warn(players, what).catch(() => {});
}
