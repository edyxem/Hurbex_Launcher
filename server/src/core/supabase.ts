// The only file that talks to Supabase (accounts and database).
//   whoIs      whose token is this?
//   asPlayer   runs a function of the database with the rights of that player: Row Level Security
//              decides, exactly as when Hurbex asks by itself;
//   asServer   the few functions made for the server alone (supabase/migrations/…_live.sql).
import type { Env, Player } from '../env.ts';
import { ApiError } from './errors.ts';

const LONGEST_WAIT_MS = 8000;

async function ask(url: string, init: RequestInit): Promise<Response> {
    let response: Response;
    try {
        response = await fetch(url, { ...init, signal: AbortSignal.timeout(LONGEST_WAIT_MS) });
    } catch {
        throw new ApiError(503, 'unavailable');
    }
    if (response.ok) return response;
    await response.body?.cancel();
    switch (response.status) {
        case 401: throw new ApiError(401, 'signed_out');
        case 403: throw new ApiError(403, 'refused');
        case 429: throw new ApiError(429, 'too_fast');
        default: throw response.status >= 500 ? new ApiError(503, 'unavailable') : new ApiError(400, 'bad_request');
    }
}

export async function whoIs(env: Env, token: string): Promise<Player> {
    const response = await ask(`${env.SUPABASE_URL}/auth/v1/user`, {
        headers: { apikey: env.SUPABASE_ANON_KEY, Authorization: `Bearer ${token}` },
    });
    const user = await response.json<{ id?: unknown }>();
    if (typeof user.id !== 'string') throw new ApiError(401, 'signed_out');
    return { id: user.id, token };
}

async function run<T>(env: Env, name: string, inputs: object, headers: Record<string, string>): Promise<T> {
    const response = await ask(`${env.SUPABASE_URL}/rest/v1/rpc/${name}`, {
        method: 'POST',
        headers: { ...headers, 'Content-Type': 'application/json' },
        body: JSON.stringify(inputs),
    });
    const text = await response.text();
    return (text ? JSON.parse(text) : null) as T;
}

export function asPlayer<T>(env: Env, player: Player, name: string, inputs: object): Promise<T> {
    return run<T>(env, name, inputs, { apikey: env.SUPABASE_ANON_KEY, Authorization: `Bearer ${player.token}` });
}

export function asServer<T>(env: Env, name: string, inputs: object): Promise<T> {
    const key = env.SUPABASE_SERVER_KEY;
    // The older keys of Supabase are tokens too, and must be given twice; the new ones must not.
    return run<T>(env, name, inputs, key.startsWith('eyJ') ? { apikey: key, Authorization: `Bearer ${key}` } : { apikey: key });
}
