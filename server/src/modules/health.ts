// GET /v1/health: is the server up? Tells nothing else.
import { Hono } from 'hono';
import type { Module } from '../core/module.ts';
import type { AppEnv } from '../env.ts';

export const health: Module = {
    name: 'health',
    routes: new Hono<AppEnv>().get('/', c => c.json({ ok: true })),
};
