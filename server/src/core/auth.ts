// Put before the routes that need a player: reads "Authorization: Bearer …", asks Supabase whose it
// is, and leaves the answer in c.var.player. The token is never taken from the address of the
// request: addresses end up in logs.
import { createMiddleware } from 'hono/factory';
import type { AppEnv } from '../env.ts';
import { ApiError } from './errors.ts';
import { spend } from './limits.ts';
import { whoIs } from './supabase.ts';

export const signedIn = createMiddleware<AppEnv>(async (c, next) => {
    const token = /^Bearer ([\w.~+/=-]{1,4096})$/.exec(c.req.header('Authorization') ?? '')?.[1];
    if (!token) throw new ApiError(401, 'signed_out');
    const player = await whoIs(c.env, token);
    await spend(c.env.PER_PLAYER, player.id);
    c.set('player', player);
    await next();
});
