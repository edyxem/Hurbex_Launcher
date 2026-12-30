-- The Hurbex name of a player who signs in with Discord is their Discord name: nothing is asked
-- (F-PL-05, before v1.1). They change it whenever they want (choose_name). Tested by
-- supabase/tests/run.ps1. sync_friends() calls it for a player without a name.
--
-- It is read in auth.identities, what Discord itself told Supabase; never in the "user metadata",
-- which a player can rewrite. Gives the name taken, or null: no Discord login, a name is asked.
create function private.take_discord_name() returns text
language plpgsql security definer set search_path = '' as $$
declare
    me uuid := auth.uid();
    base text;
    wanted text;
    mine text;
begin
    -- "full_name" is the user name of Discord; "name" is the same with the old "#1234" after it.
    select left(regexp_replace(lower(coalesce(nullif(i.identity_data ->> 'full_name', ''), split_part(i.identity_data ->> 'name', '#', 1), '')),
                               '[^a-z0-9_.]', '', 'g'), 20)
        into base from auth.identities i where i.user_id = me and i.provider = 'discord' limit 1;
    if not found then return null; end if;
    wanted := base;
    for try in 1..30 loop
        if char_length(wanted) >= 3 then
            insert into public.profiles (id, username) values (me, wanted) on conflict do nothing;
            select username into mine from public.profiles where id = me;
            if mine is not null then return mine; end if;
        end if;
        -- Taken, or too short: four digits after it.
        wanted := case when char_length(base) < 2 then 'player' else left(base, 16) end || lpad(floor(random() * 10000)::int::text, 4, '0');
    end loop;
    return null;
end; $$;
revoke all on function private.take_discord_name() from public, anon;
grant execute on function private.take_discord_name() to authenticated;
