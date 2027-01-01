-- Friends, chat and groups, ready for players (before v1.1). Tested with several players by
-- supabase/tests/run.ps1.
-- What the test found in the older rules:
--   * no migration opened the social tables to signed-in players. That only works if the project
--     opens new tables by itself (older Supabase projects do); otherwise no request and no message
--     could be sent. Now it is written here, and works the same in both cases;
--   * two players adding each other left a second request behind, for ever;
--   * a message could be empty or dated by its sender, an invitation sent already accepted.
-- New here: read marks, groups (F-AM-13).

-- ---- 1. Who may do what: each table opened column by column, Row Level Security decides the rows ----
revoke all on public.friendships, public.presence, public.messages, public.invites, public.plans, public.wishlist
    from public, anon, authenticated;
revoke all on public.profiles from public, anon;
revoke all on public.translations from public, anon, authenticated; -- the server function only
grant select, insert, update, delete on public.profiles, public.friendships, public.presence, public.messages,
    public.invites, public.plans, public.wishlist to service_role;

grant delete on public.profiles to authenticated;
grant select, delete on public.friendships to authenticated; -- asking: ask_friend() below
grant update (status) on public.friendships to authenticated;
grant select, delete on public.presence to authenticated;
grant insert (user_id, game_name, since), update (user_id, game_name, since) on public.presence to authenticated;
grant select on public.messages to authenticated;
grant insert (sender, recipient, body) on public.messages to authenticated;
grant select on public.invites to authenticated;
grant insert (sender, recipient, game_name), update (answer) on public.invites to authenticated;
grant select, delete on public.plans to authenticated;
grant insert (owner, friend, game_name, starts_at), update (game_name, starts_at) on public.plans to authenticated;
-- Nothing in Hurbex writes these yet, and they had no limit: closed until something does (one could
-- keep gigabytes there). Whoever opens one gives it a limit first (94_open_columns.test.sql checks it).
grant select, delete on public.wishlist to authenticated;
revoke insert (avatar_url, accent_color, status, linked_accounts), update (avatar_url, accent_color, status, linked_accounts)
    on public.profiles from authenticated;

alter table public.messages add constraint messages_not_blank check (body ~ '\S');
alter table public.invites  add constraint invites_game  check (game_name ~ '\S' and char_length(game_name) <= 200);
alter table public.plans    add constraint plans_game    check (game_name ~ '\S' and char_length(game_name) <= 200);
alter table public.presence add constraint presence_game check (char_length(game_name) <= 200);
alter table public.wishlist add constraint wishlist_game check (game_name ~ '\S' and char_length(game_name) <= 200);
create index messages_between on public.messages (least(sender, recipient), greatest(sender, recipient), id);
create index invites_recipient on public.invites (recipient, id);

create function private.touch_presence() returns trigger language plpgsql as $$
begin
    new.updated_at := now();
    return new;
end; $$;
create trigger presence_touched before insert or update on public.presence
    for each row execute function private.touch_presence();

-- ---- 2. One friendship at most between two players, whoever asked ----
delete from public.friendships f using public.friendships other
    where f.requester = other.addressee and f.addressee = other.requester
      and (f.status, f.created_at, f.requester) > (other.status, other.created_at, other.requester);
create unique index friendships_pair on public.friendships (least(requester, addressee), greatest(requester, addressee));
drop policy if exists "friendships_ask" on public.friendships;

-- "Add a friend" with their exact name. Gives: 'asked'; 'accepted' (they had already asked: both
-- want it); 'already' (friends); 'unknown' (also for somebody who blocked this player: they are not
-- told); 'blocked' (by this player: to unblock first); 'yourself'; 'too_many' (50 requests waiting).
create function public.ask_friend(name text) returns text
language plpgsql security definer set search_path = '' as $$
declare
    me uuid := auth.uid();
    them uuid;
    state text;
begin
    perform private.spend('request'); -- every name tried counts (..._limits.sql)
    select p.id into them from public.profiles p where p.username = lower(trim(ask_friend.name));
    if me is null or them is null then return 'unknown'; end if;
    if them = me then return 'yourself'; end if;
    if exists (select 1 from public.blocks b where b.blocker = me and b.blocked = them) then return 'blocked'; end if;
    if private.blocked_between(me, them) then return 'unknown'; end if;
    update public.friendships set status = 'accepted' where requester = them and addressee = me and status = 'pending';
    if found then return 'accepted'; end if;
    if (select count(*) from public.friendships where requester = me and status = 'pending') >= 50 then return 'too_many'; end if;
    insert into public.friendships (requester, addressee, status) values (me, them, 'pending') on conflict do nothing;
    if found then return 'asked'; end if;
    -- Already a row: friends, asked before, or they asked at this very moment.
    update public.friendships set status = 'accepted' where requester = them and addressee = me and status = 'pending';
    if found then return 'accepted'; end if;
    select f.status into state from public.friendships f where f.requester in (me, them) and f.addressee in (me, them);
    return case when state = 'accepted' then 'already' else 'asked' end;
end; $$;

-- ---- 3. Groups: 3 to 20 people, to talk or to play ----
create table public.groups (
    id uuid primary key default gen_random_uuid(),
    name text not null check (name ~ '\S' and char_length(name) <= 30),
    game_name text check (game_name ~ '\S' and char_length(game_name) <= 200), -- null = a group to talk
    created_at timestamptz not null default now()
);
create table public.group_members (
    group_id uuid not null references public.groups on delete cascade,
    user_id uuid not null references public.profiles on delete cascade,
    joined_at timestamptz not null default now(),
    primary key (group_id, user_id)
);
create index group_members_user on public.group_members (user_id);
create table public.group_messages (
    id bigint generated always as identity primary key,
    group_id uuid not null references public.groups on delete cascade,
    sender uuid not null references public.profiles on delete cascade,
    body text check (body ~ '\S' and char_length(body) <= 2000),
    game_name text check (game_name ~ '\S' and char_length(game_name) <= 200), -- an invitation of everybody
    created_at timestamptz not null default now(),
    check ((body is null) <> (game_name is null))
);
create index group_messages_group on public.group_messages (group_id, id);
create table public.group_answers ( -- to an invitation of the group
    message_id bigint not null references public.group_messages on delete cascade,
    user_id uuid not null references public.profiles on delete cascade,
    answer text not null check (answer in ('join', 'later', 'no')),
    primary key (message_id, user_id)
);
create table public.group_plans ( -- one planned game per group
    group_id uuid primary key references public.groups on delete cascade,
    owner uuid not null references public.profiles on delete cascade,
    game_name text not null check (game_name ~ '\S' and char_length(game_name) <= 200),
    starts_at timestamptz not null
);

-- How far a player has read: only they see it.
create table public.chat_reads (
    user_id uuid not null references public.profiles on delete cascade,
    friend uuid not null references public.profiles on delete cascade,
    last_message bigint not null,
    primary key (user_id, friend)
);
create table public.group_reads (
    user_id uuid not null references public.profiles on delete cascade,
    group_id uuid not null references public.groups on delete cascade,
    last_message bigint not null,
    primary key (user_id, group_id)
);

alter table public.groups         enable row level security;
alter table public.group_members  enable row level security;
alter table public.group_messages enable row level security;
alter table public.group_answers  enable row level security;
alter table public.group_plans    enable row level security;
alter table public.chat_reads     enable row level security;
alter table public.group_reads    enable row level security;

revoke all on public.groups, public.group_members, public.group_messages, public.group_answers, public.group_plans,
    public.chat_reads, public.group_reads from public, anon, authenticated;
grant select, insert, update, delete on public.groups, public.group_members, public.group_messages,
    public.group_answers, public.group_plans, public.chat_reads, public.group_reads to service_role;
grant select on public.groups, public.group_members, public.group_messages, public.group_answers to authenticated;
grant insert (group_id, sender, body, game_name) on public.group_messages to authenticated;
grant insert (message_id, user_id, answer), update (message_id, user_id, answer) on public.group_answers to authenticated;
grant select, delete on public.group_plans to authenticated;
grant insert (group_id, owner, game_name, starts_at), update (group_id, owner, game_name, starts_at)
    on public.group_plans to authenticated;
grant select, insert, update on public.chat_reads, public.group_reads to authenticated;

-- When this player joined the group; null = not a member. Out of reach of the REST API.
create function private.joined_at(the_group uuid, player uuid) returns timestamptz
language sql stable security definer set search_path = '' as $$
    select joined_at from public.group_members where group_id = the_group and user_id = player;
$$;
-- The group of a message that this player may read; null = none.
create function private.may_read_invitation(message bigint, player uuid) returns boolean
language sql stable security definer set search_path = '' as $$
    select exists (select 1 from public.group_messages m join public.group_members g using (group_id)
                   where m.id = message and m.game_name is not null and g.user_id = player and m.created_at >= g.joined_at);
$$;
create function private.same_group(a uuid, b uuid) returns boolean
language sql stable security definer set search_path = '' as $$
    select exists (select 1 from public.group_members x join public.group_members y using (group_id)
                   where x.user_id = a and y.user_id = b);
$$;

create policy "groups_read" on public.groups for select to authenticated
    using (private.joined_at(id, auth.uid()) is not null);
create policy "group_members_read" on public.group_members for select to authenticated
    using (private.joined_at(group_id, auth.uid()) is not null);
-- A new member does not read what was said before they came; nobody reads somebody they blocked.
create policy "group_messages_read" on public.group_messages for select to authenticated
    using (created_at >= private.joined_at(group_id, auth.uid())
           and sender not in (select b.blocked from public.blocks b where b.blocker = auth.uid()));
create policy "group_messages_send" on public.group_messages for insert to authenticated
    with check (sender = auth.uid() and private.joined_at(group_id, auth.uid()) is not null);
create policy "group_answers_read" on public.group_answers for select to authenticated
    using (private.may_read_invitation(message_id, auth.uid()));
create policy "group_answers_give" on public.group_answers for insert to authenticated
    with check (user_id = auth.uid() and private.may_read_invitation(message_id, auth.uid()));
create policy "group_answers_change" on public.group_answers for update to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid() and private.may_read_invitation(message_id, auth.uid()));
create policy "group_plans_read" on public.group_plans for select to authenticated
    using (private.joined_at(group_id, auth.uid()) is not null);
create policy "group_plans_make" on public.group_plans for insert to authenticated
    with check (owner = auth.uid() and private.joined_at(group_id, auth.uid()) is not null);
create policy "group_plans_change" on public.group_plans for update to authenticated
    using (private.joined_at(group_id, auth.uid()) is not null)
    with check (owner = auth.uid() and private.joined_at(group_id, auth.uid()) is not null);
create policy "group_plans_delete" on public.group_plans for delete to authenticated
    using (private.joined_at(group_id, auth.uid()) is not null);
create policy "chat_reads_mine" on public.chat_reads for all to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());
create policy "group_reads_mine" on public.group_reads for all to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());

-- The members of a group see each other's name and picture, even without being friends.
drop policy if exists "profiles_read" on public.profiles;
create policy "profiles_read" on public.profiles for select to authenticated
    using (id = auth.uid() or private.knows(auth.uid(), id) or private.same_group(auth.uid(), id));

-- The last one to leave (or to delete their account) takes the group with them.
create function private.end_empty_group() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    delete from public.groups g where g.id = old.group_id
        and not exists (select 1 from public.group_members m where m.group_id = old.group_id);
    return null;
end; $$;
create trigger group_left after delete on public.group_members
    for each row execute function private.end_empty_group();

-- Creating, adding, leaving: functions only, so that the rules cannot be gone around. The errors
-- have the names of groupProblem() (src/core/FriendsRules.cpp).
-- Two players, one of whom blocked the other, are never put together (F-AM-10). Who does it is told
-- no more than "not these players together": not that somebody blocked somebody. 42501 = "403 refused".
create function private.refuse_blocked(player uuid, others uuid[]) returns void
language plpgsql stable set search_path = '' as $$
begin
    if exists (select 1 from unnest(others) other where private.blocked_between(player, other)) then
        raise exception 'not_together' using errcode = '42501';
    end if;
end; $$;
create function public.create_group(name text, members uuid[], game text default null) returns uuid
language plpgsql security definer set search_path = '' as $$
declare
    me uuid := auth.uid();
    chosen uuid[];
    made uuid;
begin
    select array_agg(distinct m) into chosen from unnest(members) m where m <> me and private.are_friends(me, m);
    if me is null or coalesce(cardinality(chosen), 0) < 2 then raise exception 'group_too_small'; end if;
    if cardinality(chosen) > 19 then raise exception 'group_too_big'; end if;
    if name is null or name !~ '\S' then raise exception 'group_name_missing'; end if;
    if char_length(trim(name)) > 30 then raise exception 'group_name_too_long'; end if;
    perform private.refuse_blocked(m, chosen) from unnest(chosen) m;
    insert into public.groups (name, game_name) values (trim(create_group.name), nullif(trim(game), '')) returning id into made;
    insert into public.group_members (group_id, user_id) select made, m from unnest(chosen || me) m;
    return made;
end; $$;

create function public.add_to_group(the_group uuid, player uuid) returns void
language plpgsql security definer set search_path = '' as $$
declare me uuid := auth.uid();
begin
    perform 1 from public.groups where id = the_group for update; -- two adds at once cannot pass 20
    if me is null or private.joined_at(the_group, me) is null then raise exception 'not_in_group'; end if;
    if not private.are_friends(me, player) then raise exception 'not_a_friend'; end if;
    perform private.spend('member');
    if private.joined_at(the_group, player) is null
       and (select count(*) from public.group_members where group_id = the_group) >= 20 then
        raise exception 'group_too_big';
    end if;
    perform private.refuse_blocked(player, array(select user_id from public.group_members where group_id = the_group));
    insert into public.group_members (group_id, user_id) values (the_group, player) on conflict do nothing;
end; $$;

create function public.leave_group(the_group uuid) returns void
language sql security definer set search_path = '' as $$
    delete from public.group_members where group_id = the_group and user_id = auth.uid();
$$;

revoke all on function public.ask_friend(text), public.create_group(text, uuid[], text), public.add_to_group(uuid, uuid),
    public.leave_group(uuid) from public, anon;
grant execute on function public.ask_friend(text), public.create_group(text, uuid[], text), public.add_to_group(uuid, uuid),
    public.leave_group(uuid) to authenticated;
revoke all on function private.joined_at(uuid, uuid), private.may_read_invitation(bigint, uuid), private.same_group(uuid, uuid),
    private.touch_presence(), private.end_empty_group(), private.refuse_blocked(uuid, uuid[]) from public, anon;
grant execute on function private.joined_at(uuid, uuid), private.may_read_invitation(bigint, uuid), private.same_group(uuid, uuid)
    to authenticated;
