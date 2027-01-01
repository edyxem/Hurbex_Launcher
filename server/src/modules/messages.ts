// Between two friends: messages, invitations to play, planned games. Each route takes what the
// function of the same subject takes in the database (…_friends_sync.sql), which decides if it may.
//   POST /v1/messages/send    {"player", "message", "key"}   key: known twice = written once
//   POST /v1/messages/delete  {"message"}                   its number; only one's own
//   POST /v1/messages/invite  {"player", "game"}
//   POST /v1/messages/answer  {"invite", "answer"}
//   POST /v1/messages/plan    {"player", "game", "at_ms"}
import { Hono } from 'hono';
import { action } from '../core/action.ts';
import { id, number, oneOf, text } from '../core/check.ts';
import type { Module } from '../core/module.ts';
import type { AppEnv } from '../env.ts';

const friend = (me: string, sent: Record<string, unknown>) => ({ ask: 'live_friend', about: { player: me, other: sent.player } });

export const messages: Module = {
    name: 'messages',
    routes: new Hono<AppEnv>()
        .post('/send', ...action('messages', { does: 'send_message', takes: { player: id, message: text(2000), key: id }, warns: friend }))
        .post('/delete', ...action('messages', {
            does: 'delete_message', takes: { message: number },
            warns: (me, _, friendOfIt) => ({ ask: 'live_friend', about: { player: me, other: friendOfIt } }),
        }))
        .post('/invite', ...action('messages', { does: 'send_invite', takes: { player: id, game: text(200) }, warns: friend }))
        .post('/answer', ...action('messages', {
            does: 'answer_invite', takes: { invite: number, answer: oneOf('join', 'later', 'no') },
            warns: (me, sent) => ({ ask: 'live_invite', about: { player: me, invite: sent.invite } }),
        }))
        .post('/plan', ...action('messages', { does: 'plan_game', takes: { player: id, game: text(200), at_ms: number }, warns: friend })),
};
