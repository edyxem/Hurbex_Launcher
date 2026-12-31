// Reads the JSON a request carries: an object, and a small one.
import type { Context } from 'hono';
import type { AppEnv } from '../env.ts';
import { ApiError } from './errors.ts';

const BIGGEST = 16 * 1024;

export async function readBody(c: Context<AppEnv>): Promise<Record<string, unknown>> {
    if (Number(c.req.header('Content-Length') ?? 0) > BIGGEST) throw new ApiError(413, 'too_big');
    const text = await c.req.text();
    if (text.length > BIGGEST) throw new ApiError(413, 'too_big');
    let value: unknown;
    try {
        value = JSON.parse(text);
    } catch {
        throw new ApiError(400, 'bad_request');
    }
    if (typeof value !== 'object' || value === null || Array.isArray(value)) throw new ApiError(400, 'bad_request');
    return value as Record<string, unknown>;
}
