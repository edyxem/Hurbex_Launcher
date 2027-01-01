// What a request must hold. pick() keeps only the fields that are asked for, and refuses the whole
// request when one of them is not what it should be. The database checks again, with its own rules.
import { ApiError } from './errors.ts';

export type Check = (value: unknown) => boolean;
export type Shape = Record<string, Check>;
export type Picked = Record<string, unknown>;

export const id: Check = v => typeof v === 'string' && /^[\w-]{1,64}$/.test(v); // a player, a group, a key
export const number: Check = v => Number.isSafeInteger(v) && (v as number) >= 0;
export const text = (longest: number): Check => v => typeof v === 'string' && v.trim() !== '' && [...v].length <= longest;
export const oneOf = (...words: string[]): Check => v => words.includes(v as string);
export const orNull = (check: Check): Check => v => v === null || check(v);
export const listOf = (check: Check, most: number): Check => v => Array.isArray(v) && v.length <= most && v.every(check);

export function pick(body: Picked, shape: Shape): Picked {
    return Object.fromEntries(Object.entries(shape).map(([name, fits]) => {
        const value = body[name] ?? null; // left out = null
        if (!fits(value)) throw new ApiError(400, 'bad_request');
        return [name, value];
    }));
}
