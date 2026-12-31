// PUT /v1/presence {"game": "Elden Ring" or null, "since": milliseconds or null}: what the player
// plays now. Hurbex never sends a hidden game, and the database keeps nothing for a player who
// does not share. The friends whose Hurbex is open know it at once.
// Being online is not said here: it is having a live connection.
import { Hono } from 'hono';
import { signedIn } from '../core/auth.ts';
import { readBody } from '../core/body.ts';
import { ApiError } from '../core/errors.ts';
import type { Module } from '../core/module.ts';
import { asPlayer } from '../core/supabase.ts';
import type { AppEnv } from '../env.ts';
import { hubOf } from '../live/Hub.ts';

export const presence: Module = {
    name: 'presence',
    routes: new Hono<AppEnv>().put('/', signedIn, async c => {
        const { game = null, since = null } = await readBody(c);
        const gameFine = game === null || (typeof game === 'string' && game.length <= 200);
        const sinceFine = since === null || (Number.isSafeInteger(since) && (since as number) >= 0);
        if (!gameFine || !sinceFine) throw new ApiError(400, 'bad_request');
        await asPlayer(c.env, c.var.player, 'set_playing', { game: game ?? '', since_ms: since });
        // It is written: should this fail, the friends see it at their next question.
        c.executionCtx.waitUntil(hubOf(c.env).tellFriendsOf(c.var.player.id).catch(() => {}));
        return c.body(null, 204);
    }),
};
