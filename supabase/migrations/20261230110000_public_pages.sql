-- The public page of a player (F-ST-08, before v1.1): https://hurbex.games/profil#<code>, which
-- anybody who has the link can open, without an account. Tested by supabase/tests/run.ps1.
--   * off at the start; the player turns it on, and sends the link themself;
--   * it shows their Hurbex name, and what they made public for their friends (shared_profiles): the
--     games, the figures, or neither. Nothing is copied: back to private there = gone from the page.
--     The photo is not on it: friends and groups only;
--   * the code is 64 random bits. No list of the pages exists, and nobody can guess one;
--   * turned off, the link is dead for good: turned on again, the page has another one.

-- 16 characters 0-9 a-f. A random uuid: its characters 13 and 17 are not random, they are left out.
create function private.random_code() returns text language sql volatile set search_path = '' as $$
    select substr(r.hex, 1, 12) || right(r.hex, 4) from (select replace(gen_random_uuid()::text, '-', '') as hex) r;
$$;
revoke all on function private.random_code() from public, anon, authenticated;

create table public.public_pages (
    owner uuid primary key references public.profiles on delete cascade,
    code text not null unique check (code ~ '^[0-9a-f]{16}$')
);
alter table public.public_pages enable row level security;
create policy "public_pages_read" on public.public_pages for select to authenticated using (owner = auth.uid());
revoke all on public.public_pages from public, anon, authenticated;
grant select on public.public_pages to authenticated; -- written by the function below only

-- Turns the page on (gives its code, the same as long as it stays on) or off (gives null).
create function public.set_public_page(shown boolean) returns text
language plpgsql security definer set search_path = '' as $$
begin
    if shown then
        insert into public.public_pages (owner, code)
            select p.id, private.random_code() from public.profiles p where p.id = auth.uid()
            on conflict (owner) do nothing;
    else
        delete from public.public_pages where owner = auth.uid();
    end if;
    return (select code from public.public_pages where owner = auth.uid());
end; $$;

-- What the page shows: {"name", "games", "figures"}; games (one name per line) and figures are null
-- when they are private. Null: no page behind this code. The only function a stranger can call.
create function public.see_public_page(link text) returns jsonb
language sql stable security definer set search_path = '' as $$
    select jsonb_build_object('name', p.username, 'games', s.games,
            'figures', case when s.level is not null then jsonb_build_object('level', s.level, 'hours', s.hours, 'badges', s.badges) end)
        from public.public_pages l
        join public.profiles p on p.id = l.owner
        left join public.shared_profiles s on s.user_id = l.owner
        where l.code = link;
$$;
revoke all on function public.set_public_page(boolean), public.see_public_page(text) from public, anon;
grant execute on function public.set_public_page(boolean) to authenticated;
grant execute on function public.see_public_page(text) to anon, authenticated;
