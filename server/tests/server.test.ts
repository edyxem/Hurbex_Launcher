// The whole server, running as at Cloudflare, with a fake Supabase behind it.
import assert from 'node:assert/strict';
import { after, before, beforeEach, test } from 'node:test';
import { connect } from 'node:net';
import { SERVER_KEY, startFakeSupabase } from './fakeSupabase.ts';
import { startServer } from './start.ts';

let supabase: Awaited<ReturnType<typeof startFakeSupabase>>;
let server: Awaited<ReturnType<typeof startServer>>;
before(async () => {
    supabase = await startFakeSupabase();
    server = await startServer(8790 + Math.floor(Math.random() * 1000), { url: supabase.url, anonKey: 'anon', serverKey: SERVER_KEY });
});
after(async () => {
    await server?.stop();
    supabase?.stop();
});
// Each test comes from an address of its own: the limits of one do not stop the next.
let address = 0;
beforeEach(() => {
    ++address;
    supabase.asked.length = 0;
    supabase.answer = 200;
});

const soon = (ms = 400) => new Promise(done => setTimeout(done, ms));
const calls = (name: string) => supabase.asked.filter(a => a.path.endsWith(name));
function put(token: string | null, body: string) {
    return fetch(`${server.url}/v1/presence`, { method: 'PUT', body, headers: { 'CF-Connecting-IP': `10.0.0.${address}`, ...(token ? { Authorization: `Bearer ${token}` } : {}) } });
}
// A live connection, as Hurbex opens it: the token in a header.
async function live(token: string) {
    const heard: any[] = [];
    let closed = 0;
    const socket = new (WebSocket as any)(`${server.url.replace('http', 'ws')}/v1/live`, { headers: { Authorization: `Bearer ${token}`, 'CF-Connecting-IP': `10.0.0.${address}` } }) as WebSocket;
    socket.onmessage = e => heard.push(JSON.parse(String(e.data)));
    socket.onclose = e => { closed = e.code; };
    const opened = await new Promise<boolean>(done => {
        socket.onopen = () => done(true);
        socket.onerror = () => done(false);
    });
    return { opened, heard, socket, closed: () => closed, bye: async () => { socket.close(1000); await soon(); } };
}
const CHANGED = { type: 'changed', what: 'presence' };

test('a stranger gets nothing, and Supabase is not even asked', async () => {
    assert.equal((await put(null, '{"game":"X"}')).status, 401);
    assert.equal((await fetch(`${server.url}/v1/live`)).status, 401);
    assert.equal((await fetch(`${server.url}/v1/live?token=token-aya`)).status, 401); // never read from the address
    assert.equal((await fetch(`${server.url}/v1/presence`, { method: 'PUT', body: '{}', headers: { Authorization: 'Basic token-aya' } })).status, 401);
    assert.equal(supabase.asked.length, 0);
});

test('a false token is refused, without a detail', async () => {
    const answer = await put('token-false', '{"game":"X"}');
    assert.equal(answer.status, 401);
    assert.deepEqual(await answer.json(), { error: 'signed_out' });
    assert.equal((await live('token-false')).opened, false);
    assert.equal(calls('set_playing').length + calls('live_seen').length, 0);
});

test('nobody passes for another player', async () => {
    // The name of the header the hub believes, sent from outside.
    const eve = await fetch(`${server.url}/v1/live`, { headers: { 'x-hurbex-player': 'aya' } });
    assert.equal(eve.status, 401);
    const answer = await fetch(`${server.url}/v1/presence`, { method: 'PUT', body: '{"game":"X","player":"aya","user_id":"aya"}',
        headers: { Authorization: 'Bearer token-eve', 'x-hurbex-player': 'aya', 'CF-Connecting-IP': `10.0.0.${address}` } });
    assert.equal(answer.status, 204);
    await soon();
    // Written with Eve's own token, never with the rights of the server; and only what is known is passed on.
    assert.deepEqual(calls('set_playing').map(a => [a.authorization, a.apikey, a.body]), [['Bearer token-eve', 'anon', { game: 'X', since_ms: null }]]);
    assert.deepEqual(calls('live_friends').map(a => a.body), [{ player: 'eve' }]);
});

test('odd bodies are refused', async () => {
    for (const body of ['', 'nothing', '[]', 'null', '{"game":5}', `{"game":"${'a'.repeat(201)}"}`, '{"since":"now"}', '{"since":-1}', '{"since":1.5}']) {
        assert.equal((await put('token-eve', body)).status, 400, body.slice(0, 30));
    }
    assert.equal((await put('token-eve', `{"game":"${'a'.repeat(20_000)}"}`)).status, 413);
    assert.equal(calls('set_playing').length, 0);
});

test('Supabase in trouble: said in one word, nothing inside is shown', async () => {
    for (const [theirs, ours, word] of [[500, 503, 'unavailable'], [403, 403, 'refused'], [429, 429, 'too_fast'], [404, 400, 'bad_request']] as const) {
        supabase.answer = theirs;
        const answer = await put('token-eve', '{"game":"X"}');
        assert.equal(answer.status, ours);
        assert.deepEqual(await answer.json(), { error: word });
    }
});

test('an unknown address of the API', async () => {
    const answer = await fetch(`${server.url}/v1/players`);
    assert.equal(answer.status, 404);
    assert.deepEqual(await answer.json(), { error: 'not_found' });
});

test('a friend arrives, plays and leaves: told at once, and only "ask again"', async () => {
    const bob = await live('token-bob'), eve = await live('token-eve');
    await soon();
    const aya = await live('token-aya');
    await soon();
    assert.deepEqual(bob.heard, [CHANGED]);
    assert.equal((await put('token-aya', '{"game":"Elden Ring","since":1000}')).status, 204);
    await soon();
    assert.deepEqual(bob.heard, [CHANGED, CHANGED]);
    await aya.bye();
    assert.deepEqual(bob.heard, [CHANGED, CHANGED, CHANGED]);
    assert.deepEqual(calls('live_seen').at(-1)?.body, { players: ['aya'], here: false });
    assert.deepEqual(eve.heard, []); // nobody's friend
    await bob.bye();
    await eve.bye();
});

test('no longer a friend: hears nothing more, without connecting again', async () => {
    const bob = await live('token-bob'), aya = await live('token-aya');
    await soon();
    supabase.friends.aya = [];
    bob.heard.length = 0;
    await put('token-aya', '{"game":"Iron Vale"}');
    await soon();
    assert.deepEqual(bob.heard, []);
    supabase.friends.aya = ['bob'];
    await aya.bye();
    await bob.bye();
});

test('a connection cut and opened again: never seen offline', async () => {
    const aya = await live('token-aya');
    await soon();
    const port = Number(new URL(server.url).port);
    // Cut without a goodbye: a raw connection, destroyed.
    const cut = connect(port, '127.0.0.1');
    await aya.bye(); // the first one leaves properly
    supabase.asked.length = 0;
    await new Promise<void>(done => {
        cut.write(`GET /v1/live HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n` +
            `Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nAuthorization: Bearer token-aya\r\nCF-Connecting-IP: 10.0.0.${address}\r\n\r\n`);
        cut.once('data', () => done());
    });
    await soon();
    cut.destroy();
    await soon();
    const again = await live('token-aya');
    await soon();
    assert.deepEqual(calls('live_seen').map(a => a.body.here), [true]); // arrived once, never left
    await again.bye();
    assert.deepEqual(calls('live_seen').map(a => a.body.here), [true, false]);
});

function post(token: string | null, path: string, body: object) {
    return fetch(`${server.url}/v1/${path}`, { method: 'POST', body: JSON.stringify(body),
        headers: { 'CF-Connecting-IP': `10.0.0.${address}`, ...(token ? { Authorization: `Bearer ${token}` } : {}) } });
}
const news = (what: string) => ({ type: 'changed', what });

test('a message: written with the rights of who sends it, the friend is told at once, without a word of it', async () => {
    const bob = await live('token-bob'), eve = await live('token-eve');
    await soon();
    supabase.asked.length = 0;
    assert.equal((await post('token-aya', 'messages/send', { player: 'bob', message: 'a secret for bob', key: 'k1', sender: 'eve' })).status, 204);
    await soon();
    assert.deepEqual(calls('send_message').map(a => [a.authorization, a.apikey, a.body]),
        [['Bearer token-aya', 'anon', { player: 'bob', message: 'a secret for bob', key: 'k1' }]]);
    assert.deepEqual(bob.heard, [news('messages')]);
    assert.deepEqual(eve.heard, []);
    assert.equal((await post('token-aya', 'messages/invite', { player: 'bob', game: 'Iron Vale' })).status, 204);
    assert.equal((await post('token-aya', 'messages/plan', { player: 'bob', game: 'Iron Vale', at_ms: 1000 })).status, 204);
    await soon();
    assert.equal(bob.heard.length, 3);
    const aya = await live('token-aya');
    aya.heard.length = 0;
    assert.equal((await post('token-bob', 'messages/answer', { invite: 7, answer: 'join' })).status, 204);
    await soon();
    assert.deepEqual(aya.heard, [news('messages')]);
    for (const one of [aya, bob, eve]) await one.bye();
});

test('to somebody who is not a friend: nobody is told', async () => {
    const aya = await live('token-aya');
    await soon();
    aya.heard.length = 0;
    await post('token-eve', 'messages/send', { player: 'aya', message: 'hello', key: 'k2' }); // the real database refuses it too
    supabase.answer = 403;
    assert.equal((await post('token-eve', 'messages/send', { player: 'aya', message: 'hello', key: 'k3' })).status, 403);
    await soon();
    assert.deepEqual(aya.heard, []);
    supabase.answer = 200;
    await aya.bye();
});

test('a group: all the others are told; who leaves tells them too, then hears nothing', async () => {
    const aya = await live('token-aya'), bob = await live('token-bob'), eve = await live('token-eve');
    await soon();
    const clear = () => [aya, bob, eve].forEach(one => { one.heard.length = 0; });
    const heard = () => [aya, bob, eve].map(one => one.heard.length);
    clear();
    assert.equal((await post('token-aya', 'groups/create', { name: 'Trio', members: ['bob', 'eve'] })).status, 204);
    await soon();
    assert.deepEqual(heard(), [0, 1, 1]);
    assert.deepEqual(bob.heard, [news('groups')]);
    clear();
    for (const [path, body] of [['send', { the_group: 'trio', message: 'hi', key: 'k' }], ['invite', { the_group: 'trio', game: 'X' }],
        ['answer', { message: 4, answer: 'no' }], ['plan', { the_group: 'trio', game: 'X', at_ms: 5 }], ['add', { the_group: 'trio', player: 'eve' }]] as const) {
        assert.equal((await post('token-bob', `groups/${path}`, body)).status, 204, path);
    }
    await soon();
    assert.deepEqual(heard(), [5, 0, 5]);
    clear();
    assert.equal((await post('token-eve', 'groups/leave', { the_group: 'trio' })).status, 204);
    await soon();
    assert.deepEqual(heard(), [1, 1, 0]);
    await post('token-aya', 'groups/send', { the_group: 'trio', message: 'gone?', key: 'k4' });
    await soon();
    assert.deepEqual(heard(), [1, 2, 0]);
    supabase.groups.trio = ['aya', 'bob', 'eve'];
    for (const one of [aya, bob, eve]) await one.bye();
});

test('a message taken back: who has it is told, nobody when it was not one of theirs', async () => {
    const aya = await live('token-aya'), bob = await live('token-bob'), eve = await live('token-eve');
    await soon();
    const heard = () => [aya, bob, eve].map(one => one.heard.length);
    for (const one of [aya, bob, eve]) one.heard.length = 0;
    assert.equal((await post('token-aya', 'messages/delete', { message: 7 })).status, 204);
    await soon();
    assert.deepEqual(heard(), [0, 1, 0]);
    assert.equal((await post('token-bob', 'messages/delete', { message: 7 })).status, 204);
    assert.equal((await post('token-bob', 'groups/delete', { message: 8 })).status, 204);
    await soon();
    assert.deepEqual(heard(), [0, 1, 0]);
    assert.equal((await post('token-aya', 'groups/delete', { message: 8 })).status, 204);
    await soon();
    assert.deepEqual(heard(), [0, 2, 1]);
    for (const one of [aya, bob, eve]) await one.bye();
});

test('messages and groups: a stranger and odd contents are refused before the database', async () => {
    assert.equal((await post(null, 'messages/send', { player: 'bob', message: 'hi', key: 'k' })).status, 401);
    supabase.asked.length = 0;
    const long = 'a'.repeat(2001), many = Array.from({ length: 101 }, () => 'bob');
    for (const [path, body] of [['messages/send', { player: 'bob', message: long, key: 'k' }], ['messages/send', { player: 'bob', message: '  ', key: 'k' }],
        ['messages/send', { player: 'bob', message: 'hi' }], ['messages/send', { player: ['bob'], message: 'hi', key: 'k' }],
        ['messages/send', { player: "bob' or 1=1", message: 'hi', key: 'k' }], ['messages/answer', { invite: 1.5, answer: 'join' }],
        ['messages/answer', { invite: 1, answer: 'maybe' }], ['messages/delete', { message: '7' }], ['groups/delete', {}], ['messages/plan', { player: 'bob', game: 'X', at_ms: -1 }],
        ['groups/create', { name: 'x', members: many }], ['groups/create', { name: 'x', members: 'bob' }], ['groups/send', { the_group: null, message: 'x', key: 'k' }]] as const) {
        assert.equal((await post('token-eve', path, body)).status, 400, `${path} ${JSON.stringify(body).slice(0, 60)}`);
    }
    assert.ok(supabase.asked.every(a => a.path === '/auth/v1/user'));
    assert.equal((await fetch(`${server.url}/v1/messages/send`, { headers: { Authorization: 'Bearer token-eve', 'CF-Connecting-IP': `10.0.0.${address}` } })).status, 404);
});

test('the connection only speaks: whoever writes into it is cut off', async () => {
    const eve = await live('token-eve');
    eve.socket.send('{"type":"changed"}');
    await soon();
    assert.equal(eve.closed(), 1008);
});

test('five connections at most for a player, the oldest goes; and not without end', async () => {
    // A player of this test only: ten connections a minute are allowed, the other tests would use some.
    const all = [];
    for (let i = 0; i < 6; ++i) all.push(await live('token-zoe'));
    await soon();
    assert.deepEqual(all.map(one => one.socket.readyState === WebSocket.OPEN), [false, true, true, true, true, true]);
    let refused = 0;
    for (let i = 0; i < 20; ++i) { // enough for two minutes' worth, if a new one starts meanwhile
        const one = await live('token-zoe');
        one.opened ? one.socket.close(1000) : ++refused;
    }
    assert.ok(refused > 0, 'more than ten connections in a minute');
    for (const one of all) one.socket.close(1000);
});

test('one address that insists is stopped before Supabase is asked', async () => {
    const answers = await Promise.all(Array.from({ length: 160 }, () =>
        fetch(`${server.url}/v1/live`, { headers: { Authorization: 'Bearer token-false', 'CF-Connecting-IP': '10.9.9.9' } }).then(r => r.status)));
    assert.ok(answers.includes(429));
    assert.ok(calls('/user').length <= 130);
});

test('no token and no key in what the server writes', () => {
    const log = server.log();
    assert.ok(log.includes('PUT /v1/presence')); // it does write what happens
    for (const secret of ['a secret for bob', 'token-aya', 'token-bob', 'token-eve', 'token-zoe', 'token-false', SERVER_KEY]) assert.ok(!log.includes(secret), secret);
});
