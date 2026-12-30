-- What a player shows to their friends (F-AM-18, before v1.1): their library and their figures, each
-- one apart, both private at the start. Tested by supabase/tests/run.ps1.
-- Hurbex sends only the names of the installed games, without the hidden ones (F-BI-14), and only
-- while the library is shown. Private = nothing is kept here: the table itself refuses it.
-- Who sees it: friends. NOT the members of a group, nor the people with a request.
create table public.shared_profiles (
    user_id uuid primary key references public.profiles on delete cascade,
    library_shown boolean not null default false,
    figures_shown boolean not null default false,
    games text check (octet_length(games) <= 131072), -- one name per line
    hash text generated always as (md5(games)) stored, -- friends ask the games again when it changes
    level int check (level between 1 and 100000),
    hours int check (hours between 0 and 1000000),
    badges int check (badges between 0 and 10000),
    check (library_shown or games is null),
    check (figures_shown or num_nonnulls(level, hours, badges) = 0)
);
alter table public.shared_profiles enable row level security;
create policy "shared_profiles_read" on public.shared_profiles for select to authenticated
    using (user_id = auth.uid() or private.are_friends(auth.uid(), user_id));
create policy "shared_profiles_add" on public.shared_profiles for insert to authenticated with check (user_id = auth.uid());
create policy "shared_profiles_change" on public.shared_profiles for update to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());
revoke all on public.shared_profiles from anon, authenticated;
grant select, insert (user_id, library_shown, figures_shown), update (library_shown, figures_shown, games, level, hours, badges)
    on public.shared_profiles to authenticated;

-- Back to private: what was sent is erased at once.
create function public.set_shown(library boolean, figures boolean) returns void language sql set search_path = '' as $$
    insert into public.shared_profiles as s (user_id, library_shown, figures_shown) values (auth.uid(), library, figures)
        on conflict (user_id) do update set
            library_shown = excluded.library_shown, games = case when excluded.library_shown then s.games end,
            figures_shown = excluded.figures_shown, level = case when excluded.figures_shown then s.level end,
            hours = case when excluded.figures_shown then s.hours end, badges = case when excluded.figures_shown then s.badges end;
$$;
-- These two change nothing when the player went back to private meanwhile (from another PC).
create function public.set_library(games text) returns void language sql set search_path = '' as $$
    update public.shared_profiles set games = set_library.games where user_id = auth.uid() and library_shown;
$$;
create function public.set_figures(level int, hours int, badges int) returns void language sql set search_path = '' as $$
    update public.shared_profiles set level = set_figures.level, hours = set_figures.hours, badges = set_figures.badges
        where user_id = auth.uid() and figures_shown;
$$;
-- The games of a friend, one name per line; null = private.
create function public.get_library(player uuid) returns text language sql stable set search_path = '' as $$
    select games from public.shared_profiles where user_id = player;
$$;
revoke all on function public.set_shown(boolean, boolean), public.set_library(text), public.set_figures(int, int, int),
    public.get_library(uuid) from public, anon;
grant execute on function public.set_shown(boolean, boolean), public.set_library(text), public.set_figures(int, int, int),
    public.get_library(uuid) to authenticated;
