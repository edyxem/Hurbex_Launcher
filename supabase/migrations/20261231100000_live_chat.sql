-- Who the server of Hurbex (server/) warns when players talk, invite each other or plan a game.
-- Tested by supabase/tests/run.ps1.
-- For the server alone (role service_role), like …_live.sql. `player` is always who did it: each
-- function gives nobody when that player has nothing to do with the person, the group or the
-- invitation, so a made-up number warns no stranger. What was written is never read here.

-- A friend: a message, an invitation to play, a planned game.
create function public.live_friend(player uuid, other uuid) returns uuid[]
language sql stable security definer set search_path = '' as $$
    select case when private.are_friends(player, other) then array[other] else '{}' end;
$$;

-- The other players of a group, except those who blocked this one, or were blocked.
create function public.live_group(player uuid, the_group uuid) returns uuid[]
language sql stable security definer set search_path = '' as $$
    select coalesce(array_agg(m.user_id), '{}') from public.group_members m
    where m.group_id = the_group and m.user_id <> player
      and private.joined_at(the_group, player) is not null and not private.blocked_between(player, m.user_id);
$$;

-- An invitation was answered: the friend who sent it, or the group.
create function public.live_invite(player uuid, invite bigint) returns uuid[]
language sql stable security definer set search_path = '' as $$
    select coalesce(array_agg(i.sender), '{}') from public.invites i where i.id = invite and i.recipient = player;
$$;
create function public.live_group_invite(player uuid, message bigint) returns uuid[]
language sql stable security definer set search_path = '' as $$
    select coalesce((select public.live_group(player, m.group_id) from public.group_messages m
                     where m.id = message and m.game_name is not null), '{}');
$$;

revoke all on function public.live_friend(uuid, uuid), public.live_group(uuid, uuid), public.live_invite(uuid, bigint),
    public.live_group_invite(uuid, bigint) from public, anon, authenticated;
grant execute on function public.live_friend(uuid, uuid), public.live_group(uuid, uuid), public.live_invite(uuid, bigint),
    public.live_group_invite(uuid, bigint) to service_role;
