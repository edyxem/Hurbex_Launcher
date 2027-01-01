// The server of Hurbex: where a request arrives. It only puts the modules together; each one is in
// src/modules, and what they share in src/core. See README.md.
import { Hono } from 'hono';
import { ApiError } from './core/errors.ts';
import { spend } from './core/limits.ts';
import type { Module } from './core/module.ts';
import type { AppEnv } from './env.ts';
import { groups } from './modules/groups.ts';
import { health } from './modules/health.ts';
import { live } from './modules/live.ts';
import { messages } from './modules/messages.ts';
import { presence } from './modules/presence.ts';

const modules: Module[] = [health, live, presence, messages, groups];

const app = new Hono<AppEnv>();
// Before anything else, so that a stranger who insists costs almost nothing.
app.use(async (c, next) => {
    await spend(c.env.PER_ADDRESS, c.req.header('CF-Connecting-IP') ?? 'unknown');
    await next();
});
for (const module of modules) app.route(`/v1/${module.name}`, module.routes);

app.notFound(c => c.json({ error: 'not_found' }, 404));
app.onError((error, c) => {
    if (error instanceof ApiError) return c.json({ error: error.message }, error.status);
    console.error(`${c.req.method} ${c.req.path}: ${error.name}`); // never what the player sent
    return c.json({ error: 'server_error' }, 500);
});

export { Hub } from './live/Hub.ts';
export default app;
