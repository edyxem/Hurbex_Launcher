-- What the Friends screen of Hurbex calls (before v1.1). Tested by supabase/tests/run.ps1.
-- Hurbex reads and writes only through these functions, never the tables directly: one request
-- brings the whole screen, and nothing is sent again while nothing changed. They run with the
-- rights of the player who calls them ("security invoker", the default): Row Level Security still
-- decides what may be read or written. Times are milliseconds since 1970.

-- ---- Small changes to the tables ----
-- The same message sent twice (the answer was lost on the way) is kept once.
alter table public.messages       add column client_key text check (char_length(client_key) between 8 and 64);
alter table public.group_messages add column client_key text check (char_length(client_key) between 8 and 64);
create unique index messages_once       on public.messages       (sender, client_key);
create unique index group_messages_once on public.group_messages (sender, client_key);
grant insert (client_key) on public.messages, public.group_messages to authenticated;
alter table public.chat_reads add column last_invite bigint not null default 0; -- like last_message
-- Friends thanks to the requester's invitation link (…_invite_links.sql).
alter table public.friendships add column by_link boolean not null default false;
-- Their live connection ended (…_live.sql): offline at once, without waiting for the three minutes.
alter table public.presence add column gone boolean not null default false;

-- ---- Taking back what one wrote ----
-- The message is really erased. What stays for 30 days is its number: Hurbex only asks for the new
-- messages, so the PC of the others, which has it already, must be told that it is gone.
create table private.erased (
    message bigint not null,
    the_group uuid references public.groups on delete cascade, -- null: between two friends
    sender uuid not null references public.profiles on delete cascade,
    recipient uuid references public.profiles on delete cascade,
    written_at timestamptz not null, -- sync_friends(): "what came after this one" still works
    at timestamptz not null default now()
);
create unique index erased_once on private.erased (message, (the_group is null));
create index erased_for on private.erased (recipient, at);
create index erased_by on private.erased (sender, at);
create index erased_in on private.erased (the_group, at);
create index erased_at on private.erased (at);
alter table private.erased enable row level security; -- no policy: the functions below only
revoke all on private.erased from public, anon, authenticated;

-- Each gives who to warn (a friend, a group), for the server; null: not written by this player, or
-- gone already. Only one's own messages: nobody erases what somebody else wrote.
create function public.delete_message(message bigint) returns uuid
language plpgsql security definer set search_path = '' as $$
declare gone public.messages;
begin
    delete from public.messages m where m.id = message and m.sender = auth.uid() returning * into gone;
    if gone.id is null then return null; end if;
    delete from private.erased where at < now() - interval '30 days';
    insert into private.erased (message, sender, recipient, written_at) values (gone.id, gone.sender, gone.recipient, gone.created_at);
    return gone.recipient;
end; $$;
create function public.delete_group_message(message bigint) returns uuid
language plpgsql security definer set search_path = '' as $$
declare gone public.group_messages;
begin
    delete from public.group_messages m where m.id = message and m.sender = auth.uid() and m.body is not null returning * into gone;
    if gone.id is null then return null; end if;
    delete from private.erased where at < now() - interval '30 days';
    insert into private.erased (message, the_group, sender, written_at) values (gone.id, gone.group_id, gone.sender, gone.created_at);
    return gone.group_id;
end; $$;
-- The numbers of the messages erased around this player, for sync_friends().
create function private.erased_for(player uuid, in_groups boolean) returns jsonb
language sql stable security definer set search_path = '' as $$
    select coalesce(jsonb_agg(e.message order by e.message), '[]') from (
        select message from private.erased
        where at > now() - interval '30 days' and case when in_groups
            then the_group in (select group_id from public.group_members where user_id = player)
            else the_group is null and player in (sender, recipient) end
        order by at desc limit 500) e;
$$;
create function private.erased_written_at(number bigint, in_groups boolean) returns timestamptz
language sql stable security definer set search_path = '' as $$
    select written_at from private.erased where message = number and (the_group is null) = not in_groups;
$$;
revoke all on function private.erased_for(uuid, boolean), private.erased_written_at(bigint, boolean) from public, anon;
grant execute on function private.erased_for(uuid, boolean), private.erased_written_at(bigint, boolean) to authenticated;

-- presence.updated_at: the last sign of life of a player's Hurbex; online = less than 3 minutes ago.
-- F-AM-11: a player who does not share is seen online, without a game. Their Hurbex sends none;
-- should it send one all the same, it is not kept.
create or replace function private.touch_presence() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    new.updated_at := now();
    if auth.uid() is not null then new.gone := false; end if; -- the player's own Hurbex speaks: they are here
    if not private.shares_playing(new.user_id) then
        new.game_name := null;
        new.since := null;
    end if;
    return new;
end; $$;
create function private.sharing_changed() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    if not new.share_playing then
        update public.presence set game_name = null, since = null where user_id = new.id;
    end if;
    return null;
end; $$;
create trigger profiles_sharing after update of share_playing on public.profiles
    for each row execute function private.sharing_changed();
drop policy if exists "presence_read" on public.presence;
create policy "presence_read" on public.presence for select to authenticated
    using (user_id = auth.uid() or private.are_friends(auth.uid(), user_id));

-- The name of somebody whose group message one may read, also after they left the group. Never
-- reachable from outside: the schema "private" is not shown by the REST API.
create function private.name_of(player uuid) returns text
language sql stable security definer set search_path = '' as $$
    select username from public.profiles where id = player;
$$;
create function private.millis(at timestamptz) returns bigint
language sql immutable set search_path = '' as $$ select (extract(epoch from at) * 1000)::bigint; $$;
revoke all on function private.name_of(uuid), private.millis(timestamptz), private.sharing_changed() from public, anon;
grant execute on function private.name_of(uuid), private.millis(timestamptz) to authenticated;

-- ---- Everything the Friends screen shows, in one answer ----
-- `seen`: the mark of the last answer received; the same mark again = {"same": true}, nothing more.
-- `after_message`, `after_group_message`: the newest messages Hurbex has; 0 = the last 50 of each
-- conversation. It also calls the player "online".
create function public.sync_friends(seen text default null, after_message bigint default 0, after_group_message bigint default 0)
returns jsonb language plpgsql set search_path = '' as $$
declare
    me uuid := auth.uid();
    my_name text;
    answer jsonb;
    mark text;
    -- A message written just before the newest one may appear just after it: five seconds again.
    from_time timestamptz;
    from_group_time timestamptz;
begin
    select username into my_name from public.profiles where id = me;
    if my_name is null then
        my_name := private.take_discord_name();
    end if;
    if my_name is null then
        return jsonb_build_object('name', null); -- signed in, but no Hurbex name chosen yet
    end if;
    insert into public.presence (user_id) values (me)
        on conflict (user_id) do update set user_id = excluded.user_id
        where public.presence.updated_at < now() - interval '50 seconds' or public.presence.gone;
    select created_at - interval '5 seconds' into from_time from public.messages where id = after_message;
    select created_at - interval '5 seconds' into from_group_time from public.group_messages where id = after_group_message;
    from_time := coalesce(from_time, private.erased_written_at(after_message, false) - interval '5 seconds');
    from_group_time := coalesce(from_group_time, private.erased_written_at(after_group_message, true) - interval '5 seconds');

    with friend as (
        select p.id, p.username, s.game_name, s.since, s.updated_at,
               coalesce(s.updated_at > now() - interval '3 minutes' and not s.gone, false) as online,
               coalesce(r.last_message, 0) as last_message, coalesce(r.last_invite, 0) as last_invite,
               -- Came through this player's link, not long ago: their Hurbex tells them.
               f.by_link and f.requester = me and f.created_at > now() - interval '30 days' as by_link,
               ph.hash as photo, sh.hash as library, sh.level, sh.hours, sh.badges
        from public.friendships f
        join public.profiles p on p.id = case when f.requester = me then f.addressee else f.requester end
        left join public.presence s on s.user_id = p.id
        left join public.photos ph on ph.user_id = p.id
        left join public.shared_profiles sh on sh.user_id = p.id
        left join public.chat_reads r on r.user_id = me and r.friend = p.id
        where f.status = 'accepted' and me in (f.requester, f.addressee)
    ), chat as (
        select m.* from friend f cross join lateral (
            select * from public.messages x
            where after_message = 0 and least(x.sender, x.recipient) = least(me, f.id)
              and greatest(x.sender, x.recipient) = greatest(me, f.id)
            order by x.id desc limit 50) m
        union all
        (select * from public.messages x
         where after_message > 0 and (x.id > after_message or x.created_at > from_time)
         order by x.id limit 500)
    ), invitation as ( -- the ones shown are also the ones counted below: an older one cannot be read
        select * from public.invites where created_at > now() - interval '30 days' order by id desc limit 200
    ), group_invitation as (
        select * from public.group_messages where game_name is not null and created_at > now() - interval '30 days' order by id desc limit 200
    ), my_group as (
        select g.*, m.joined_at, coalesce(r.last_message, 0) as last_message
        from public.groups g
        join public.group_members m on m.group_id = g.id and m.user_id = me
        left join public.group_reads r on r.group_id = g.id and r.user_id = me
    ), group_chat as (
        select m.* from my_group g cross join lateral (
            select * from public.group_messages x where after_group_message = 0 and x.group_id = g.id and x.body is not null
            order by x.id desc limit 50) m
        union all
        (select * from public.group_messages x
         where after_group_message > 0 and x.body is not null and (x.id > after_group_message or x.created_at > from_group_time)
         order by x.id limit 500)
    )
    select jsonb_build_object(
        'name', my_name,
        'sharing', private.shares_playing(me),
        'library_shown', coalesce((select library_shown from public.shared_profiles where user_id = me), false),
        'figures_shown', coalesce((select figures_shown from public.shared_profiles where user_id = me), false),
        'page', (select code from public.public_pages where owner = me), -- null: no public page
        'photo', (select hash from public.photos where user_id = me), -- null: never chosen; '': taken away
        'playing', (select game_name from public.presence where user_id = me),
        'friends', (select coalesce(jsonb_agg(jsonb_build_object(
                'id', f.id, 'name', f.username, 'online', f.online,
                'playing', case when f.online then f.game_name end,
                'since', case when f.online then private.millis(f.since) end,
                'last_seen', case when not f.online then private.millis(f.updated_at) end, 'by_link', f.by_link, 'photo', f.photo,
                'library', f.library, -- the fingerprint of their games; null: private
                'figures', case when f.level is not null then jsonb_build_object('level', f.level, 'hours', f.hours, 'badges', f.badges) end,
                'unread', (select count(*) from (select 1 from public.messages x
                               where x.sender = f.id and x.recipient = me and x.id > f.last_message limit 99) u)
                        + (select count(*) from invitation x
                               where x.sender = f.id and x.recipient = me and x.id > f.last_invite)
            ) order by f.username), '[]') from friend f),
        'messages', (select coalesce(jsonb_agg(jsonb_build_object(
                'id', m.id, 'with', case when m.sender = me then m.recipient else m.sender end, 'mine', m.sender = me,
                'text', m.body, 'at', private.millis(m.created_at), 'key', case when m.sender = me then m.client_key end
            ) order by m.id), '[]') from chat m),
        'invites', (select coalesce(jsonb_agg(jsonb_build_object(
                'id', i.id, 'with', case when i.sender = me then i.recipient else i.sender end, 'mine', i.sender = me,
                'game', i.game_name, 'answer', i.answer, 'at', private.millis(i.created_at)
            ) order by i.id), '[]')
            from invitation i),
        'erased', private.erased_for(me, false), 'group_erased', private.erased_for(me, true),
        'requests', (select coalesce(jsonb_agg(jsonb_build_object('id', p.id, 'name', p.username) order by f.created_at), '[]')
            from public.friendships f join public.profiles p on p.id = f.requester
            where f.addressee = me and f.status = 'pending'),
        'sent', (select coalesce(jsonb_agg(jsonb_build_object('id', p.id, 'name', p.username) order by f.created_at), '[]')
            from public.friendships f join public.profiles p on p.id = f.addressee
            where f.requester = me and f.status = 'pending'),
        'blocked', (select coalesce(jsonb_agg(jsonb_build_object('id', b.blocked, 'name', private.name_of(b.blocked)) order by b.created_at), '[]')
            from public.blocks b where b.blocker = me),
        'plans', (select coalesce(jsonb_agg(jsonb_build_object(
                'with', case when p.owner = me then p.friend else p.owner end, 'game', p.game_name, 'at', private.millis(p.starts_at)
            ) order by p.starts_at, p.id), '[]') from public.plans p where p.starts_at > now() - interval '1 hour'),
        'groups', (select coalesce(jsonb_agg(jsonb_build_object(
                'id', g.id, 'name', g.name, 'game', g.game_name,
                'members', (select coalesce(jsonb_agg(jsonb_build_object('id', p.id, 'name', p.username, 'photo', ph.hash) order by m.joined_at, p.username), '[]')
                            from public.group_members m join public.profiles p on p.id = m.user_id
                            left join public.photos ph on ph.user_id = p.id
                            where m.group_id = g.id and m.user_id <> me),
                'unread', (select count(*) from (select 1 from public.group_messages x
                               where x.group_id = g.id and x.sender <> me and x.id > g.last_message
                                 and (x.body is not null or x.id in (select id from group_invitation)) limit 99) u),
                'plan', (select jsonb_build_object('game', p.game_name, 'at', private.millis(p.starts_at))
                         from public.group_plans p where p.group_id = g.id and p.starts_at > now() - interval '1 hour')
            ) order by g.created_at, g.id), '[]') from my_group g),
        'group_messages', (select coalesce(jsonb_agg(jsonb_build_object(
                'id', m.id, 'group', m.group_id, 'from', case when m.sender <> me then m.sender end,
                'from_name', case when m.sender <> me then private.name_of(m.sender) end,
                'text', m.body, 'at', private.millis(m.created_at), 'key', case when m.sender = me then m.client_key end
            ) order by m.id), '[]') from group_chat m),
        'group_invites', (select coalesce(jsonb_agg(jsonb_build_object(
                'id', m.id, 'group', m.group_id, 'from', case when m.sender <> me then m.sender end,
                'from_name', case when m.sender <> me then private.name_of(m.sender) end,
                'game', m.game_name, 'at', private.millis(m.created_at),
                'answer', (select a.answer from public.group_answers a where a.message_id = m.id and a.user_id = me),
                'accepted', (select count(*) from public.group_answers a where a.message_id = m.id and a.answer = 'join')
            ) order by m.id), '[]')
            from group_invitation m)
    ) into answer;
    mark := md5(answer::text);
    if mark = seen then
        return jsonb_build_object('same', true);
    end if;
    return answer || jsonb_build_object('mark', mark);
end; $$;

-- ---- What the player does ----
-- Chooses, or changes, the Hurbex name. Gives 'ok', 'name_bad' or 'name_taken'.
create function public.choose_name(name text, sharing boolean default true) returns text
language plpgsql set search_path = '' as $$
declare wanted text := lower(trim(choose_name.name));
begin
    if wanted is null or wanted !~ '^[a-z0-9_.]{3,20}$' then return 'name_bad'; end if;
    update public.profiles set username = wanted, share_playing = sharing where id = auth.uid();
    if not found then
        insert into public.profiles (id, username, share_playing) values (auth.uid(), wanted, sharing);
    end if;
    return 'ok';
exception when unique_violation then
    return 'name_taken';
end; $$;
create function public.set_sharing(sharing boolean) returns void language sql set search_path = '' as $$
    update public.profiles set share_playing = sharing where id = auth.uid();
$$;
create function public.set_playing(game text, since_ms bigint default null) returns void language sql set search_path = '' as $$
    insert into public.presence (user_id, game_name, since)
        values (auth.uid(), nullif(left(trim(game), 200), ''), case when trim(game) <> '' then to_timestamp(since_ms / 1000.0) end)
        on conflict (user_id) do update set game_name = excluded.game_name, since = excluded.since;
$$;
create function public.accept_friend(player uuid) returns void language sql set search_path = '' as $$
    update public.friendships set status = 'accepted' where requester = player and addressee = auth.uid() and status = 'pending';
$$;
-- Declines, takes back a request, or ends a friendship: the same thing. What was planned together goes too.
create function public.end_friendship(player uuid) returns void language sql set search_path = '' as $$
    delete from public.plans where (owner = player and friend = auth.uid()) or (owner = auth.uid() and friend = player);
    delete from public.friendships
        where (requester = player and addressee = auth.uid()) or (requester = auth.uid() and addressee = player);
$$;
-- Blocking (…_blocks.sql) ends the friendship, or the request. Unblocking does not bring it back.
create function public.block_player(player uuid) returns void language sql set search_path = '' as $$
    insert into public.blocks (blocker, blocked) values (auth.uid(), player) on conflict do nothing;
    select public.end_friendship(player);
$$;
create function public.unblock_player(player uuid) returns void language sql set search_path = '' as $$
    delete from public.blocks where blocker = auth.uid() and blocked = player;
$$;
create function public.send_message(player uuid, message text, key text) returns void language sql set search_path = '' as $$
    insert into public.messages (sender, recipient, body, client_key) values (auth.uid(), player, message, key)
        on conflict (sender, client_key) do nothing;
$$;
create function public.read_chat(player uuid, message bigint, invite bigint) returns void language sql set search_path = '' as $$
    insert into public.chat_reads as r (user_id, friend, last_message, last_invite) values (auth.uid(), player, message, invite)
        on conflict (user_id, friend) do update set last_message = greatest(r.last_message, excluded.last_message),
                                                    last_invite = greatest(r.last_invite, excluded.last_invite);
$$;
create function public.send_invite(player uuid, game text) returns void language sql set search_path = '' as $$
    insert into public.invites (sender, recipient, game_name) values (auth.uid(), player, trim(game));
$$;
create function public.answer_invite(invite bigint, answer text) returns void language sql set search_path = '' as $$
    update public.invites i set answer = answer_invite.answer where i.id = invite and i.recipient = auth.uid();
$$;
-- One planned game at a time with a friend.
create function public.plan_game(player uuid, game text, at_ms bigint) returns void language sql set search_path = '' as $$
    delete from public.plans where (owner = auth.uid() and friend = player) or (owner = player and friend = auth.uid());
    insert into public.plans (owner, friend, game_name, starts_at) values (auth.uid(), player, trim(game), to_timestamp(at_ms / 1000.0));
$$;
create function public.send_group_message(the_group uuid, message text, key text) returns void language sql set search_path = '' as $$
    insert into public.group_messages (group_id, sender, body, client_key) values (the_group, auth.uid(), message, key)
        on conflict (sender, client_key) do nothing;
$$;
create function public.read_group(the_group uuid, message bigint) returns void language sql set search_path = '' as $$
    insert into public.group_reads as r (user_id, group_id, last_message) values (auth.uid(), the_group, message)
        on conflict (user_id, group_id) do update set last_message = greatest(r.last_message, excluded.last_message);
$$;
create function public.invite_group(the_group uuid, game text) returns void language sql set search_path = '' as $$
    insert into public.group_messages (group_id, sender, game_name) values (the_group, auth.uid(), trim(game));
$$;
create function public.answer_group_invite(message bigint, answer text) returns void language sql set search_path = '' as $$
    insert into public.group_answers (message_id, user_id, answer) values (message, auth.uid(), answer_group_invite.answer)
        on conflict (message_id, user_id) do update set answer = excluded.answer;
$$;
create function public.plan_group_game(the_group uuid, game text, at_ms bigint) returns void language sql set search_path = '' as $$
    insert into public.group_plans (group_id, owner, game_name, starts_at)
        values (the_group, auth.uid(), trim(game), to_timestamp(at_ms / 1000.0))
        on conflict (group_id) do update set owner = excluded.owner, game_name = excluded.game_name, starts_at = excluded.starts_at;
$$;

do $$
declare f text;
begin
    foreach f in array array[
        'sync_friends(text, bigint, bigint)', 'choose_name(text, boolean)', 'set_sharing(boolean)', 'set_playing(text, bigint)',
        'accept_friend(uuid)', 'end_friendship(uuid)', 'block_player(uuid)', 'unblock_player(uuid)', 'send_message(uuid, text, text)', 'delete_message(bigint)',
        'delete_group_message(bigint)', 'read_chat(uuid, bigint, bigint)',
        'send_invite(uuid, text)', 'answer_invite(bigint, text)', 'plan_game(uuid, text, bigint)',
        'send_group_message(uuid, text, text)', 'read_group(uuid, bigint)', 'invite_group(uuid, text)',
        'answer_group_invite(bigint, text)', 'plan_group_game(uuid, text, bigint)'] loop
        execute format('revoke all on function public.%s from public, anon', f);
        execute format('grant execute on function public.%s to authenticated', f);
    end loop;
end; $$;
