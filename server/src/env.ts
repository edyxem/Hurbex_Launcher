// What Cloudflare gives to the server when it starts (wrangler.jsonc), and what a request carries.
import type { Hub } from './live/Hub.ts';

export interface Env {
    SUPABASE_URL: string;
    SUPABASE_ANON_KEY: string;
    SUPABASE_SERVER_KEY: string; // secret: the server's own rights, never those of a player
    HUB_REGION: string;
    HUB: DurableObjectNamespace<Hub>;
    PER_ADDRESS: RateLimit;
    PER_PLAYER: RateLimit;
    CONNECTIONS: RateLimit; // live connections opened by a player
}

export interface Player {
    id: string;
    token: string; // proves to Supabase who asks; never kept, never written in a log
}

// `player` is there on the routes behind signedIn() (core/auth.ts).
export type AppEnv = { Bindings: Env; Variables: { player: Player } };
