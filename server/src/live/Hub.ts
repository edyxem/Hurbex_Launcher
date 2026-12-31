// The hub: holds the open connections (WebSocket) of the players who have Hurbex open.
//
// What goes through a connection: only {"type":"changed","what":"presence"}, "ask again". Never a
// name, a game or a message. Hurbex then asks its usual question, and the rules of the database
// decide what that player may see: the hub cannot leak what it does not have.
//
// It is a "Durable Object" of Cloudflare: one single program for everybody, which falls asleep while
// nothing happens, the connections staying open (asleep, it costs nothing). Waking up, it has
// forgotten its variables: what must last is in its small database or attached to the connections.
//
// Online or not: the database says it (presence), told by the hub when a player arrives or leaves.
// An order lost on the way repairs itself: every two minutes the hub says who is still here, and
// a player nobody spoke of for three minutes is offline.
import { DurableObject } from 'cloudflare:workers';
import { asServer } from '../core/supabase.ts';
import type { Env } from '../env.ts';

const STILL_HERE_MS = 120_000;   // below the three minutes of sync_friends
const GRACE_MS = 15_000;         // a connection cut: time to come back before being "offline"
const RETRY_MS = 30_000;         // the database could not be told
const MOST_PER_PLAYER = 5;       // several PCs, or a connection not known to be dead yet
export const PLAYER_HEADER = 'x-hurbex-player';

export type News = { type: 'changed'; what: 'presence' };

// The one and only hub.
export function hubOf(env: Env): DurableObjectStub<Hub> {
    const hubs = env.HUB_REGION === 'eu' ? env.HUB.jurisdiction('eu') : env.HUB;
    return hubs.get(hubs.idFromName('hub'));
}

export class Hub extends DurableObject<Env> {
    constructor(ctx: DurableObjectState, env: Env) {
        super(ctx, env);
        ctx.storage.sql.exec('create table if not exists leaving (player text primary key, due integer not null)');
    }

    // A new connection. Only the live module comes here, once it knows who the player is.
    override async fetch(request: Request): Promise<Response> {
        const player = request.headers.get(PLAYER_HEADER);
        if (!player) return new Response(null, { status: 400 });
        const before = this.#open(player);
        const isBack = this.ctx.storage.sql.exec('delete from leaving where player = ? returning player', player).toArray().length > 0;
        const { 0: theirs, 1: ours } = new WebSocketPair();
        this.ctx.acceptWebSocket(ours, [player]); // may sleep while it stays open
        ours.serializeAttachment({ player, since: Date.now() });
        before.sort((a, b) => sinceOf(a) - sinceOf(b)).slice(0, Math.max(0, before.length + 1 - MOST_PER_PLAYER))
            .forEach(socket => socket.close(4000, 'too_many'));
        if (before.length === 0 && !isBack) this.ctx.waitUntil(this.#tellSeen([player], true));
        await this.#plan(Date.now() + STILL_HERE_MS);
        return new Response(null, { status: 101, webSocket: theirs });
    }

    // Something changed for the friends of this player (the presence module calls it).
    async tellFriendsOf(player: string): Promise<void> {
        this.#send(await asServer<string[]>(this.env, 'live_friends', { player }), { type: 'changed', what: 'presence' });
    }

    // Hurbex has nothing to say here: it uses the API.
    override webSocketMessage(socket: WebSocket): void {
        socket.close(1008, 'unexpected');
    }
    override async webSocketClose(socket: WebSocket, code: number): Promise<void> {
        await this.#closed(socket, code === 1000); // 1000: Hurbex said goodbye
    }
    override async webSocketError(socket: WebSocket): Promise<void> {
        await this.#closed(socket, false);
    }

    override async alarm(): Promise<void> {
        await this.#sayWhoLeft();
        const here = [...new Set(this.ctx.getWebSockets().filter(isOpen).map(playerOf))];
        if (here.length > 0) {
            if (Date.now() - (this.ctx.storage.kv.get<number>('said') ?? 0) >= STILL_HERE_MS - 1000) {
                this.ctx.storage.kv.put('said', Date.now());
                await asServer(this.env, 'live_still_here', { players: here }).catch(() => {}); // said again in two minutes
            }
            await this.#plan(Date.now() + STILL_HERE_MS);
        }
        const next = this.ctx.storage.sql.exec<{ due: number | null }>('select min(due) as due from leaving').one().due;
        if (next !== null) await this.#plan(next);
    }

    async #closed(socket: WebSocket, goodbye: boolean): Promise<void> {
        const player = playerOf(socket);
        if (this.#open(player).some(other => other !== socket)) return; // still here, elsewhere
        const due = goodbye ? Date.now() : Date.now() + GRACE_MS;
        this.ctx.storage.sql.exec('insert or replace into leaving (player, due) values (?, ?)', player, due);
        if (goodbye) await this.#sayWhoLeft();
        else await this.#plan(due);
    }

    async #sayWhoLeft(): Promise<void> {
        const gone = this.ctx.storage.sql.exec<{ player: string }>('delete from leaving where due <= ? returning player', Date.now())
            .toArray().map(row => row.player).filter(player => this.#open(player).length === 0);
        if (gone.length === 0 || await this.#tellSeen(gone, false)) return;
        for (const player of gone) {
            this.ctx.storage.sql.exec('insert or ignore into leaving (player, due) values (?, ?)', player, Date.now() + RETRY_MS);
        }
        await this.#plan(Date.now() + RETRY_MS);
    }

    // Writes in the database that they are here, or gone, then tells their friends.
    async #tellSeen(players: string[], here: boolean): Promise<boolean> {
        try {
            this.#send(await asServer<string[]>(this.env, 'live_seen', { players, here }), { type: 'changed', what: 'presence' });
            return true;
        } catch {
            return false;
        }
    }

    #send(players: string[], news: News): void {
        const text = JSON.stringify(news);
        for (const player of players) {
            for (const socket of this.#open(player)) socket.send(text);
        }
    }

    #open(player: string): WebSocket[] {
        return this.ctx.getWebSockets(player).filter(isOpen);
    }

    // Rings at this time, unless it already rings before.
    async #plan(at: number): Promise<void> {
        const planned = await this.ctx.storage.getAlarm();
        if (planned === null || at < planned) await this.ctx.storage.setAlarm(at);
    }
}

type Attached = { player: string; since: number };
const isOpen = (socket: WebSocket) => socket.readyState === WebSocket.OPEN;
const playerOf = (socket: WebSocket) => (socket.deserializeAttachment() as Attached).player;
const sinceOf = (socket: WebSocket) => (socket.deserializeAttachment() as Attached).since;
