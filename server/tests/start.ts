// Starts the server on this PC as Cloudflare would run it ("wrangler dev"), in front of the Supabase
// given: the fake one of the tests, or the trial one (trial.ts). Everything stops with stop().
import { spawn, spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

export async function startServer(port: number, supabase: { url: string; anonKey: string; serverKey: string }, shown = false) {
    const root = fileURLToPath(new URL('..', import.meta.url));
    const kept = mkdtempSync(join(tmpdir(), 'hurbex-server-'));
    const values = { SUPABASE_URL: supabase.url, SUPABASE_ANON_KEY: supabase.anonKey, SUPABASE_SERVER_KEY: supabase.serverKey, HUB_REGION: 'here' };
    const child = spawn(process.execPath, [join(root, 'node_modules/wrangler/bin/wrangler.js'), 'dev', '--ip', '127.0.0.1', '--port', String(port),
        '--persist-to', kept, '--show-interactive-dev-session=false', ...Object.entries(values).flatMap(([k, v]) => ['--var', `${k}:${v}`])],
        { cwd: root, windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'], env: { ...process.env, CI: '1', WRANGLER_SEND_METRICS: 'false' } });
    let log = '';
    for (const out of [child.stdout, child.stderr]) {
        out.setEncoding('utf8').on('data', part => {
            log += part;
            if (shown) process.stdout.write(part);
        });
    }
    const stop = async () => {
        const over = new Promise(done => (child.exitCode === null ? child.once('exit', done) : done(0)));
        // Its own children too (workerd): Windows does not stop them with their parent.
        if (process.platform === 'win32') spawnSync('taskkill', ['/pid', String(child.pid), '/t', '/f'], { windowsHide: true });
        else child.kill();
        await over;
        rmSync(kept, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
    };
    const url = `http://127.0.0.1:${port}`;
    for (const until = Date.now() + 60_000; ;) {
        const up = await fetch(`${url}/v1/health`).then(r => r.ok, () => false);
        if (up) return { url, stop, log: () => log };
        if (Date.now() > until || child.exitCode !== null) {
            await stop();
            throw new Error(`the server did not start:\n${log}`);
        }
        await new Promise(wait => setTimeout(wait, 200));
    }
}
