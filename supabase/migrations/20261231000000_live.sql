-- What the server of Hurbex (server/) says and asks for the live connection. Tested by
-- supabase/tests/run.ps1.
-- For the server alone: it calls them with its own secret key (role service_role). A player, signed
-- in or not, is refused. They only give the numbers of the players to warn that "something changed":
-- what each one may see is still decided by sync_friends, with that player's own rights.

create function private.friends_of(players uuid[]) returns uuid[]
language sql stable security definer set search_path = '' as $$
    select coalesce(array_agg(distinct case when f.requester = any(players) then f.addressee else f.requester end), '{}')
    from public.friendships f
    where f.status = 'accepted' and (f.requester = any(players) or f.addressee = any(players));
$$;

-- These players arrived (their first connection), or left (the last one ended). Gives who to warn.
-- Somebody without a Hurbex name, or whose account was deleted meanwhile, is left out.
create function public.live_seen(players uuid[], here boolean) returns uuid[]
language plpgsql security definer set search_path = '' as $$
begin
    if here then
        insert into public.presence (user_id) select p.id from public.profiles p where p.id = any(players)
            on conflict (user_id) do update set gone = false;
    else -- the game too: should they still be playing, their Hurbex says it again when it comes back
        update public.presence set gone = true, game_name = null, since = null where user_id = any(players);
    end if;
    -- Both ends arriving together: each one is warned about the other.
    return private.friends_of(players);
end; $$;

-- Every two minutes: they are still connected.
create function public.live_still_here(players uuid[]) returns void
language sql security definer set search_path = '' as $$
    insert into public.presence (user_id) select p.id from public.profiles p where p.id = any(players)
        on conflict (user_id) do update set gone = false;
$$;

-- What this player plays changed: who to warn. Nobody when they do not share it (F-AM-11), so that
-- not even the moment of the change is told.
create function public.live_friends(player uuid) returns uuid[]
language sql stable security definer set search_path = '' as $$
    select case when private.shares_playing(player) then private.friends_of(array[player]) else '{}' end;
$$;

revoke all on function private.friends_of(uuid[]), public.live_seen(uuid[], boolean), public.live_still_here(uuid[]),
    public.live_friends(uuid) from public, anon, authenticated;
grant execute on function public.live_seen(uuid[], boolean), public.live_still_here(uuid[]), public.live_friends(uuid) to service_role;
