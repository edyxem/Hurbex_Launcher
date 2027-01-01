// The groups: making one, who is in it, and what is said there.
//   POST /v1/groups/create  {"name", "members": [...], "game" or null}
//   POST /v1/groups/add     {"the_group", "player"}
//   POST /v1/groups/leave   {"the_group"}
//   POST /v1/groups/send    {"the_group", "message", "key"}
//   POST /v1/groups/delete  {"message"}   its number; only one's own
//   POST /v1/groups/invite  {"the_group", "game"}
//   POST /v1/groups/answer  {"message", "answer"}   message: the number of the invitation
//   POST /v1/groups/plan    {"the_group", "game", "at_ms"}
import { Hono } from 'hono';
import { action } from '../core/action.ts';
import { id, listOf, number, oneOf, orNull, text } from '../core/check.ts';
import type { Module } from '../core/module.ts';
import type { AppEnv } from '../env.ts';

const everybody = (me: string, sent: Record<string, unknown>) => ({ ask: 'live_group', about: { player: me, the_group: sent.the_group } });

export const groups: Module = {
    name: 'groups',
    routes: new Hono<AppEnv>()
        .post('/create', ...action('groups', {
            does: 'create_group', takes: { name: text(100), members: listOf(id, 100), game: orNull(text(200)) },
            warns: (me, _, made) => ({ ask: 'live_group', about: { player: me, the_group: made } }),
        }))
        .post('/add', ...action('groups', { does: 'add_to_group', takes: { the_group: id, player: id }, warns: everybody }))
        .post('/leave', ...action('groups', { does: 'leave_group', takes: { the_group: id }, warns: everybody, warnedBefore: true }))
        .post('/send', ...action('groups', { does: 'send_group_message', takes: { the_group: id, message: text(2000), key: id }, warns: everybody }))
        .post('/delete', ...action('groups', {
            does: 'delete_group_message', takes: { message: number },
            warns: (me, _, groupOfIt) => ({ ask: 'live_group', about: { player: me, the_group: groupOfIt } }),
        }))
        .post('/invite', ...action('groups', { does: 'invite_group', takes: { the_group: id, game: text(200) }, warns: everybody }))
        .post('/answer', ...action('groups', {
            does: 'answer_group_invite', takes: { message: number, answer: oneOf('join', 'later', 'no') },
            warns: (me, sent) => ({ ask: 'live_group_invite', about: { player: me, message: sent.message } }),
        }))
        .post('/plan', ...action('groups', { does: 'plan_group_game', takes: { the_group: id, game: text(200), at_ms: number }, warns: everybody })),
};
