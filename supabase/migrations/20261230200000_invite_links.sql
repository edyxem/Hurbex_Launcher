-- "Invite a friend to Hurbex" (F-AM-17, before v1.1): a link that the player copies and sends
-- themself, https://hurbex.games/invitation#<code>. Tested by supabase/tests/run.ps1.
--   * the link says nothing about the player: its code is 64 random bits, and only somebody signed
--     in can ask whose it is;
--   * opening it tells nobody anything. They become friends when the one who received it accepts:
--     the owner already said yes, by sending the link;
--   * one link per player. It works for 30 days after they last copied it, for several friends;
--     the player can stop it, and ending a friendship stops it too (or that person could come back);
--   * between two players when one blocked the other, a link is worth nothing.

create table public.invite_links (
    owner uuid primary key references public.profiles on delete cascade,
    code text not null unique check (code ~ '^[0-9a-f]{16}$'),
    expires_at timestamptz not null
);
alter table public.invite_links enable row level security; -- no policy: the functions below only
revoke all on public.invite_links from public, anon, authenticated;
grant select, insert, update, delete on public.invite_links to service_role;

-- The code of the player's link, made if there is none. Asking for it gives it 30 more days.
create function public.my_invite_link() returns text
language sql security definer set search_path = '' as $$
    -- A random uuid: its characters 13 and 17 are not random, they are left out.
    insert into public.invite_links as l (owner, code, expires_at)
        select p.id, substr(r.hex, 1, 12) || right(r.hex, 4), now() + interval '30 days'
        from public.profiles p, (select replace(gen_random_uuid()::text, '-', '') as hex) r
        where p.id = auth.uid()
        on conflict (owner) do update
            set code = case when l.expires_at > now() then l.code else excluded.code end, expires_at = excluded.expires_at
        returning code;
$$;

create function public.stop_invite_link() returns void language sql security definer set search_path = '' as $$
    delete from public.invite_links where owner = auth.uid();
$$;

-- Whose link is it? {"state": "open" | "friends" | "yourself", "id", "name"}, or {"state": "unknown"}.
create function public.look_invite_link(link text) returns jsonb
language sql stable security definer set search_path = '' as $$
    select coalesce((
        select jsonb_build_object('id', p.id, 'name', p.username, 'state',
            case when p.id = auth.uid() then 'yourself' when private.are_friends(p.id, auth.uid()) then 'friends' else 'open' end)
        from public.invite_links l join public.profiles p on p.id = l.owner
        where l.code = link and l.expires_at > now() and auth.uid() is not null
          and not private.blocked_between(p.id, auth.uid())), '{"state": "unknown"}');
$$;

-- Friends at once. Gives 'accepted', 'already', 'yourself' or 'unknown' (stopped, or too old).
create function public.accept_invite_link(link text) returns text
language plpgsql security definer set search_path = '' as $$
declare
    me uuid := auth.uid();
    them uuid;
begin
    select l.owner into them from public.invite_links l where l.code = link and l.expires_at > now();
    if them is null or not exists (select 1 from public.profiles where id = me) then return 'unknown'; end if;
    if them = me then return 'yourself'; end if;
    if private.blocked_between(me, them) then return 'unknown'; end if;
    insert into public.friendships (requester, addressee, status, by_link) values (them, me, 'accepted', true) on conflict do nothing;
    if found then return 'accepted'; end if;
    -- One of them had asked the other: both want it now.
    update public.friendships set status = 'accepted'
        where status = 'pending' and requester in (me, them) and addressee in (me, them);
    return case when found then 'accepted' else 'already' end;
end; $$;

create function private.friendship_ended() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    delete from public.invite_links where owner = auth.uid();
    return null;
end; $$;
create trigger friendship_ended after delete on public.friendships
    for each row when (old.status = 'accepted') execute function private.friendship_ended();

revoke all on function private.friendship_ended(), public.my_invite_link(), public.stop_invite_link(),
    public.look_invite_link(text), public.accept_invite_link(text) from public, anon;
grant execute on function public.my_invite_link(), public.stop_invite_link(), public.look_invite_link(text),
    public.accept_invite_link(text) to authenticated;
