// GET /v1/live: opens the live connection (WebSocket) of the player signed in. See live/Hub.ts.
import { Hono } from 'hono';
import { signedIn } from '../core/auth.ts';
import { ApiError } from '../core/errors.ts';
import { spend } from '../core/limits.ts';
import type { Module } from '../core/module.ts';
import type { AppEnv } from '../env.ts';
import { hubOf, PLAYER_HEADER } from '../live/Hub.ts';

export const live: Module = {
    name: 'live',
    routes: new Hono<AppEnv>().get('/', signedIn, async c => {
        if (c.req.header('Upgrade')?.toLowerCase() !== 'websocket') throw new ApiError(426, 'websocket_only');
        await spend(c.env.CONNECTIONS, c.var.player.id);
        // A request of our own: nothing the player wrote goes to the hub, least of all their token.
        return hubOf(c.env).fetch('https://hub/', { headers: { Upgrade: 'websocket', [PLAYER_HEADER]: c.var.player.id } });
    }),
};
