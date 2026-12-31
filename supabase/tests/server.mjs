// A small imitation of Supabase, for trials on this PC only (started by run.ps1 -Serve): sign up,
// sign in, and the functions of supabase/migrations, run by the throw-away PostgreSQL with the
// identity of the player, as the real server does. No e-mail is checked, every account is
// accepted, nothing is kept once it stops. The server of Hurbex (server/, "npm run trial") goes in
// front of it, with the key "trial-server-key". It only listens to this PC (127.0.0.1).
import http from 'node:http';
import { execFile } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { createHash, randomUUID, scryptSync } from 'node:crypto';

const [port, psql, dbPort] = process.argv.slice(2);
const accounts = new Map(); // e-mail -> { id, email, password }
const tokens = new Map();   // access or refresh token -> account
const codes = new Map();    // code given after the "page of Discord" -> { account, challenge }
let requests = 0;

// Runs SQL; `values` become psql variables, written :'name' in the text (psql quotes them).
function sql(text, values = {}) {
    const args = ['-X', '-q', '-A', '-t', '-h', '127.0.0.1', '-p', dbPort, '-U', 'postgres', '-d', 'postgres',
        '-v', 'ON_ERROR_STOP=1', '-v', 'VERBOSITY=verbose'];
    return new Promise((resolve, reject) => {
        const set = Object.entries(values).map(([k, v]) => `\\set ${k} '${v.replace(/[\\']/g, c => c === '\\' ? '\\\\' : "\\'").replace(/\n/g, '\\n').replace(/\r/g, '\\r')}'\n`).join('');
        const child = execFile(psql, args, { windowsHide: true, maxBuffer: 1 << 26, env: { ...process.env, PGCLIENTENCODING: 'UTF8' } },
            (error, out, err) => error ? reject(new Error(err || String(error))) : resolve(out.trim()));
        child.stdin.end(set + text);
    });
}

const hash = password => scryptSync(password, 'trial', 32).toString('hex');
function session(account) {
    const access = randomUUID(), refresh = randomUUID();
    tokens.set(access, account).set(refresh, account);
    return [200, { access_token: access, refresh_token: refresh, expires_in: 3600, user: { id: account.id, email: account.email, ...account.discord } }];
}
const refused = (status, code) => [status, { code: status, error_code: code, msg: code }];

async function auth(path, query, body, account) {
    if (path === 'user') return account ? [200, { id: account.id, email: account.email }] : refused(401, 'bad_jwt');
    if (path === 'signup') {
        if (accounts.has(body.email)) return refused(400, 'user_already_exists');
        const id = await sql("insert into auth.users (email) values (:'email') returning id", { email: body.email });
        accounts.set(body.email, { id, email: body.email, password: hash(body.password) });
        return session(accounts.get(body.email));
    }
    if (path === 'token' && query.get('grant_type') === 'password') {
        const account = accounts.get(body.email);
        return account && account.password === hash(body.password) ? session(account) : refused(400, 'invalid_credentials');
    }
    if (path === 'token' && query.get('grant_type') === 'pkce') {
        const given = codes.get(body.auth_code);
        const fine = given && createHash('sha256').update(body.code_verifier).digest('base64url') === given.challenge;
        return fine && codes.delete(body.auth_code) ? session(given.account) : refused(400, 'flow_state_not_found');
    }
    if (path === 'token') {
        const account = tokens.get(body.refresh_token);
        return account && tokens.delete(body.refresh_token) ? session(account) : refused(400, 'refresh_token_not_found');
    }
    // The page of Discord: accepted at once, for the Discord player named in "trial_user"; the answer
    // is the link that the browser would open.
    if (path === 'authorize') {
        const user = query.get('trial_user'), back = query.get('redirect_to');
        if (!user) return [302, null, { location: `${back}?error=access_denied&error_description=refused` }];
        const email = `${user}@discord.invalid`, avatar_url = `http://127.0.0.1:${port}/avatars/${user}.jpg`;
        if (!accounts.has(email)) {
            const id = await sql(`with u as (insert into auth.users (email) values (:'email') returning id)
                insert into auth.identities select id, 'discord', :'user', jsonb_build_object('full_name', :'user', 'name', :'user' || '#0') from u
                returning user_id`, { email, user });
            accounts.set(email, { id, email, discord: { app_metadata: { providers: ['discord'] }, user_metadata: { avatar_url } } });
        }
        const code = randomUUID();
        codes.set(code, { account: accounts.get(email), challenge: query.get('code_challenge') });
        return [302, null, { location: `${back}?code=${code}` }];
    }
    return path === 'logout' ? [204, null] : refused(404, 'not_found');
}

const signatures = new Map(); // function -> "name text, sharing boolean"
async function call(name, account, body, server = false) {
    if (!/^[a-z_]+$/.test(name)) return [404, { code: 'PGRST202' }];
    if (!signatures.has(name)) {
        signatures.set(name, await sql(`select string_agg(quote_ident(n) || ' ' || format_type(t, null), ', ')
            from pg_proc p, unnest(p.proargnames, p.proargtypes::oid[]) a(n, t)
            where p.proname = :'name' and p.pronamespace = 'public'::regnamespace and t is not null`, { name }));
    }
    const given = signatures.get(name).split(', ').filter(a => a && a.split(' ')[0].replace(/"/g, '') in body);
    const inputs = given.map(a => a.split(' ')[0]);
    const from = given.length ? ` from json_to_record(:'body') as b(${given.join(', ')})` : '';
    const claims = JSON.stringify(account ? { sub: account.id } : {});
    const role = server ? 'service_role' : account ? 'authenticated' : 'anon';
    const out = await sql(`begin; select set_config('request.jwt.claims', :'claims', true) \\g nul
        set local role ${role};
        select to_json(public.${name}(${inputs.map(i => `${i} => b.${i}`).join(', ')}))${from}; commit;`, { claims, body: JSON.stringify(body) });
    if (name === 'delete_account') accounts.delete(account.email); // the same person can sign up again
    return out ? [200, JSON.parse(out)] : [204, null];
}

http.createServer((req, res) => {
    // As the real server: a page of a website may call it (the public page of a player).
    res.setHeader('Access-Control-Allow-Origin', '*');
    if (req.method === 'OPTIONS') {
        res.writeHead(204, { 'Access-Control-Allow-Headers': 'apikey, content-type' }).end();
        return;
    }
    if (req.url.startsWith('/avatars/')) { // the photo of every Discord player: a picture of this project
        res.writeHead(200, { 'Content-Type': 'image/jpeg' }).end(readFileSync(new URL('../../docs/images/en/home.jpg', import.meta.url)));
        return;
    }
    let text = '';
    req.setEncoding('utf8').on('data', part => { text += part; }).on('end', async () => {
        const url = new URL(req.url, 'http://127.0.0.1');
        const token = (req.headers.authorization || '').replace('Bearer ', '');
        let answer;
        try {
            const body = text ? JSON.parse(text) : {};
            const [, kind, , ...rest] = url.pathname.split('/');
            answer = kind === 'auth' ? await auth(rest[0], url.searchParams, body, tokens.get(token))
                : kind === 'rest' && rest[0] === 'rpc' ? await call(rest[1], tokens.get(token), body, req.headers.apikey === 'trial-server-key')
                : [404, {}];
        } catch (error) { // as PostgREST: what a rule refuses is 403, a mistake is 400, an unknown function 404
            const [, code, message] = /ERROR: +(\w{5}): (.*)/.exec(error.message) || [null, 'XX000', error.message];
            answer = [code.startsWith('PT') ? Number(code.slice(2)) : code === '42501' ? 403 : code === '42883' ? 404 : 400, { code, message }];
        }
        const out = answer[1] === null ? '' : JSON.stringify(answer[1]);
        console.log(`${++requests} ${new Date().toISOString().slice(11, 23)} ${url.pathname.slice(1)} ${answer[0]} ${Buffer.byteLength(out)} ${answer[0] >= 400 ? out : ''}`);
        res.writeHead(answer[0], { 'Content-Type': 'application/json', ...answer[2] }).end(out);
    });
}).listen(Number(port), '127.0.0.1', () => console.log(`ready: http://127.0.0.1:${port} (Enter stops it)`));
process.stdin.on('data', () => process.exit(0)).on('error', () => {});
