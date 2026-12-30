-- Blocking a player (F-AM-10, before v1.1). Tested by supabase/tests/run.ps1.
--   * the blocked player is told nothing: for them, no player has that name any more, and an
--     invitation link of the one who blocked them no longer works;
--   * nobody can ask, write to or invite somebody without being their friend, and blocking ends the
--     friendship: here is only what stops them from coming back;
--   * in a group they are both in, the one who blocked no longer receives what the other writes.
-- block_player() and unblock_player() are with the other actions, in …_friends_sync.sql.

create table public.blocks (
    blocker uuid not null references public.profiles on delete cascade,
    blocked uuid not null references public.profiles on delete cascade,
    created_at timestamptz not null default now(),
    primary key (blocker, blocked),
    check (blocker <> blocked)
);
create index blocks_blocked on public.blocks (blocked);
alter table public.blocks enable row level security;
revoke all on public.blocks from public, anon, authenticated;
grant select, delete on public.blocks to authenticated;
grant insert (blocker, blocked) on public.blocks to authenticated;
grant select, insert, update, delete on public.blocks to service_role;
-- Each player sees and changes their own list only: being blocked cannot be read anywhere.
create policy "blocks_mine" on public.blocks for all to authenticated
    using (blocker = auth.uid()) with check (blocker = auth.uid());

-- Did one of them block the other? Out of reach of the REST API, and of the players.
create function private.blocked_between(a uuid, b uuid) returns boolean
language sql stable security definer set search_path = '' as $$
    select exists (select 1 from public.blocks
                   where (blocker = a and blocked = b) or (blocker = b and blocked = a));
$$;
revoke all on function private.blocked_between(uuid, uuid) from public, anon, authenticated;

create or replace function public.find_player(name text)
returns table (id uuid, username text, avatar_url text, accent_color text, level int)
language sql stable security definer set search_path = '' as $$
    select p.id, p.username, p.avatar_url, p.accent_color, p.level
    from public.profiles p where p.username = lower(trim(name)) and not private.blocked_between(p.id, auth.uid());
$$;
