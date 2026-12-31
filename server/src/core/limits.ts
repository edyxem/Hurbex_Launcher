// Limits against abuse, counted by Cloudflare: by address before the sign-in, by player after it.
// They are approximate, and each place in the world counts its own: a first wall. The exact limits
// (messages, requests, invitations…) are in the database (supabase/migrations/…_limits.sql).
import { ApiError } from './errors.ts';

export async function spend(limit: RateLimit, who: string): Promise<void> {
    if (!(await limit.limit({ key: who })).success) throw new ApiError(429, 'too_fast');
}
