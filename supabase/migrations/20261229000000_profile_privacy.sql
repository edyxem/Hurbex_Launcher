-- What a player may read of the OTHER players (before v1.1).
-- What the old rules allowed, with any account and the public anon key: listing every player of
-- Hurbex, with their Discord id, their Discord name and their linked accounts.
-- Rules now:
--   * profiles: one's own, and those of the players one has a friendship or a request with;
--   * discord_id, discord_username and linked_accounts: nobody but their owner (my_profile());
--   * anybody else is only found by their exact username (find_player()): no list, no guess.

-- ---- what the other rules need to know, out of reach of the REST API ----
create or replace function private.shares_playing(player uuid) returns boolean
language sql stable security definer set search_path = public as $$
    select coalesce((select share_playing from public.profiles where id = player), false);
$$;
create or replace function private.shares_wishlist(player uuid) returns boolean
language sql stable security definer set search_path = public as $$
    select coalesce((select share_wishlist from public.profiles where id = player), false);
$$;
create or replace function private.knows(a uuid, b uuid) returns boolean -- friends, or a request between them
language sql stable security definer set search_path = public as $$
    select exists (select 1 from public.friendships
                   where (requester = a and addressee = b) or (requester = b and addressee = a));
$$;
revoke all on function private.shares_playing(uuid), private.shares_wishlist(uuid), private.knows(uuid, uuid)
    from public, anon;
grant execute on function private.shares_playing(uuid), private.shares_wishlist(uuid), private.knows(uuid, uuid)
    to authenticated;

drop policy if exists "presence_read" on public.presence;
create policy "presence_read" on public.presence for select to authenticated
    using (user_id = auth.uid() or (private.are_friends(auth.uid(), user_id) and private.shares_playing(user_id)));
drop policy if exists "wishlist_read" on public.wishlist;
create policy "wishlist_read" on public.wishlist for select to authenticated
    using (user_id = auth.uid() or (private.are_friends(auth.uid(), user_id) and private.shares_wishlist(user_id)));

-- ---- profiles ----
drop policy if exists "profiles_read" on public.profiles;
create policy "profiles_read" on public.profiles for select to authenticated
    using (id = auth.uid() or private.knows(auth.uid(), id));
revoke select on public.profiles from anon, authenticated;
grant select (id, username, bio, avatar_url, accent_color, status, level) on public.profiles to authenticated;

-- One's own profile, whole.
create or replace function public.my_profile() returns setof public.profiles
language sql stable security definer set search_path = public as $$
    select * from public.profiles where id = auth.uid();
$$;
-- The player with exactly this username, to send a friend request.
create or replace function public.find_player(name text)
returns table (id uuid, username text, avatar_url text, accent_color text, level int)
language sql stable security definer set search_path = public as $$
    select p.id, p.username, p.avatar_url, p.accent_color, p.level
    from public.profiles p where p.username = lower(trim(name));
$$;
revoke all on function public.my_profile(), public.find_player(text) from public, anon;
grant execute on function public.my_profile(), public.find_player(text) to authenticated;
