// A module of the server: one subject, one folder or file in src/modules, its routes under
// /v1/<name>. Adding one = writing it, then adding it to the list of src/index.ts.
import type { Hono } from 'hono';
import type { AppEnv } from '../env.ts';

export interface Module {
    name: string;
    routes: Hono<AppEnv>;
}
