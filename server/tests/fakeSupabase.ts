// A fake Supabase for the tests: four players, and a list of everything it was asked.
import http from 'node:http';
import type { AddressInfo } from 'node:net';

export const SERVER_KEY = 'the-secret-server-key';
export type Asked = { path: string; apikey: string; authorization: string; body: any };

export async function startFakeSupabase() {
    const players = new Map([['token-aya', 'aya'], ['token-bob', 'bob'], ['token-eve', 'eve'], ['token-zoe', 'zoe']]);
    const friends: Record<string, string[]> = { aya: ['bob'], bob: ['aya'], eve: [], zoe: [] };
    const groups: Record<string, string[]> = { trio: ['aya', 'bob', 'eve'] };
    const asked: Asked[] = [];
    const fake = { asked, friends, groups, answer: 200, url: '', stop: () => server.close() };
    const server = http.createServer(async (req, res) => {
        let text = '';
        for await (const part of req) text += part;
        const { apikey = '', authorization = '' } = req.headers as Record<string, string>;
        const body = text ? JSON.parse(text) : null, path = req.url ?? '';
        asked.push({ path, apikey, authorization, body });
        const say = (status: number, value?: unknown) => res.writeHead(status).end(value === undefined ? '' : JSON.stringify(value));
        const player = players.get(authorization.replace('Bearer ', ''));
        if (path === '/auth/v1/user') return player ? say(200, { id: player }) : say(401, { msg: 'secret detail' });
        if (fake.answer !== 200) return say(fake.answer, { message: 'secret detail' });
        const called = path.split('/').at(-1) ?? '';
        if (called === 'create_group') return player ? say(200, 'trio') : say(401);
        if (called === 'delete_message') return player ? say(200, player === 'aya' && body.message === 7 ? 'bob' : null) : say(401); // 7: from aya to bob
        if (called === 'delete_group_message') return player ? say(200, player === 'aya' && body.message === 8 ? 'trio' : null) : say(401);
        if (called === 'leave_group' && player) groups[body.the_group] = (groups[body.the_group] ?? []).filter(p => p !== player);
        if (/^(set_playing|send_|answer_|plan_|invite_group|add_to_group|leave_group)/.test(called)) return player ? say(204) : say(401);
        if (apikey !== SERVER_KEY) return say(403);
        if (path.endsWith('/live_seen')) return say(200, [...new Set(body.players.flatMap((p: string) => friends[p] ?? []))]);
        if (path.endsWith('/live_friends')) return say(200, friends[body.player] ?? []);
        const others = (group: string) => (groups[group]?.includes(body.player) ? groups[group].filter(p => p !== body.player) : []);
        if (called === 'live_friend') return say(200, (friends[body.player] ?? []).filter(p => p === body.other));
        if (called === 'live_invite') return say(200, body.player === 'bob' ? ['aya'] : []);
        if (called === 'live_group') return say(200, others(body.the_group));
        if (called === 'live_group_invite') return say(200, others('trio'));
        return path.endsWith('/live_still_here') ? say(204) : say(404);
    });
    await new Promise<void>(ready => server.listen(0, '127.0.0.1', ready));
    fake.url = `http://127.0.0.1:${(server.address() as AddressInfo).port}`;
    return fake;
}
