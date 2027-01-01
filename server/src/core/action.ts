// Most routes do the same three things: check what was sent, write it in the database with the
// rights of the player, warn the others. action() makes such a route from its description.
import { createFactory } from 'hono/factory';
import type { AppEnv } from '../env.ts';
import type { News } from '../live/Hub.ts';
import { signedIn } from './auth.ts';
import { readBody } from './body.ts';
import { pick, type Picked, type Shape } from './check.ts';
import { warn, whoToWarn, type Warned } from './news.ts';
import { asPlayer } from './supabase.ts';

export interface Action {
    does: string;      // the function of the database; its inputs have the names of `takes`
    takes: Shape;
    // Who to warn. `made`: what the function gave back.
    warns: (me: string, sent: Picked, made: unknown) => Warned;
    warnedBefore?: boolean; // asked before it is done: after leaving a group, one no longer knows who is in it
}

export function action(what: News['what'], { does, takes, warns, warnedBefore = false }: Action) {
    return createFactory<AppEnv>().createHandlers(signedIn, async c => {
        const { env, var: { player } } = c;
        const sent = pick(await readBody(c), takes);
        const before = warnedBefore ? await whoToWarn(env, warns(player.id, sent, null)) : null;
        const made = await asPlayer(env, player, does, sent);
        c.executionCtx.waitUntil((async () => warn(env, what, before ?? await whoToWarn(env, warns(player.id, sent, made))))());
        return c.body(null, 204);
    });
}
