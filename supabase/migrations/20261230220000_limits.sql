-- Limits against abuse (before v1.1): nobody sends hundreds of requests or messages in a row. Tested
-- by supabase/tests/run.ps1.
-- They are far above what a player does by hand, and they sit on the tables themselves (triggers), so
-- another program than Hurbex cannot go around them. Beyond a limit the server answers 429 "too_fast"
-- (PostgREST reads the status in the code PT429), and what was asked is not done.
--   * private.spent counts per account: one short line per kind and per span of time. It hangs on
--     the account (auth.users), not on the profile, which a player can delete and make again;
--   * a span starts at the first action; once it is over, the count starts again.

create table private.spent (
    user_id uuid not null references auth.users on delete cascade,
    what text not null,
    span interval not null,
    since timestamptz not null default now(),
    count int not null default 1,
    primary key (user_id, what, span)
);
alter table private.spent enable row level security; -- no policy: spend() only
revoke all on private.spent from public, anon, authenticated;

create function private.limits() returns table (what text, span interval, most int)
language sql immutable set search_path = '' as $$
    values ('message', interval '1 minute', 30), ('message', '1 hour', 500), ('message', '1 day', 2000),
           ('invite',  '1 minute', 10), ('invite',  '1 day', 200), -- to play: a friend, or a group
           ('plan',    '1 minute', 10), ('plan',    '1 day', 100),
           ('request', '1 minute', 10), ('request', '1 day', 100), -- names tried, found or not
           ('group',   '1 hour',   10), ('group',   '1 day',  30),
           ('member',  '1 minute', 20), ('member',  '1 day', 200), -- added to a group
           ('name',    '1 hour',   10),
           ('photo',   '1 hour',   20),
           ('library', '1 hour',   60),
           ('playing', '1 minute', 20), ('playing', '1 day', 500); -- a game started or stopped
$$;

-- One more action of this kind for the player signed in; an error when it is one too many. What the
-- server does by itself (no player signed in) is not counted.
create function private.spend(kind text) returns void
language plpgsql security definer set search_path = '' as $$
declare too_many boolean;
begin
    if auth.uid() is null then return; end if;
    with counted as (
        insert into private.spent as s (user_id, what, span)
            select auth.uid(), l.what, l.span from private.limits() l where l.what = kind order by l.span
            on conflict (user_id, what, span) do update set
                count = case when s.since + s.span <= now() then 1 else s.count + 1 end,
                since = case when s.since + s.span <= now() then now() else s.since end
            returning s.span, s.count)
    select bool_or(c.count > l.most) into too_many
        from counted c join private.limits() l on l.what = kind and l.span = c.span;
    if too_many then raise exception 'too_fast' using errcode = 'PT429'; end if;
end; $$;

create function private.spend_one() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    perform private.spend(tg_argv[0]);
    return null;
end; $$;
revoke all on function private.limits(), private.spend(text), private.spend_one() from public, anon, authenticated;

-- "after": only what was really written counts. A message sent again because the answer got lost is
-- already there (same client_key): it does not count twice.
create trigger messages_limit after insert on public.messages for each row execute function private.spend_one('message');
create trigger invites_limit after insert on public.invites for each row execute function private.spend_one('invite');
create trigger plans_limit after insert or update on public.plans for each row execute function private.spend_one('plan');
create trigger group_texts_limit after insert on public.group_messages for each row
    when (new.game_name is null) execute function private.spend_one('message');
create trigger group_invites_limit after insert on public.group_messages for each row
    when (new.game_name is not null) execute function private.spend_one('invite');
create trigger group_plans_limit after insert or update on public.group_plans for each row execute function private.spend_one('plan');
create trigger groups_limit after insert on public.groups for each row execute function private.spend_one('group');
create trigger names_limit after insert on public.profiles for each row execute function private.spend_one('name');
create trigger names_change_limit after update of username on public.profiles for each row
    when (new.username is distinct from old.username) execute function private.spend_one('name');
create trigger photos_limit after insert or update of image on public.photos for each row execute function private.spend_one('photo');
create trigger libraries_limit after update of games on public.shared_profiles for each row
    when (new.games is distinct from old.games) execute function private.spend_one('library');
create trigger playing_starts_limit after insert on public.presence for each row
    when (new.game_name is not null) execute function private.spend_one('playing');
create trigger playing_limit after update of game_name on public.presence for each row
    when (new.game_name is distinct from old.game_name) execute function private.spend_one('playing');
-- Asking a friend ('request') and adding somebody to a group ('member') count in their functions:
-- ask_friend() and add_to_group(), ..._friends_and_groups.sql. No table can be written without them.

-- Looking for a player without asking them: Hurbex does not use it (ask_friend() does it all), and it
-- could try names without end.
drop function public.find_player(text);
