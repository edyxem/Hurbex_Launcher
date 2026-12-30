-- What Supabase gives to every project, in its smallest form, so that our migrations run on a
-- plain PostgreSQL: the three roles, the accounts (auth.users, auth.identities) and auth.uid().
-- (The roles belong to the whole server, which holds two test databases: made once.)
select 'create role anon nologin; create role authenticated nologin; create role service_role nologin bypassrls'
    where not exists (select 1 from pg_roles where rolname = 'anon') \gexec
create schema auth;
create table auth.users (id uuid primary key default gen_random_uuid(), email text unique not null);
create function auth.uid() returns uuid language sql stable as $$
    select nullif(nullif(current_setting('request.jwt.claims', true), '')::json ->> 'sub', '')::uuid;
$$;
-- What Discord said about a player who signed in with it (only the columns we read).
create table auth.identities (
    user_id uuid not null references auth.users on delete cascade,
    provider text not null, provider_id text not null, identity_data jsonb not null, unique (provider, provider_id));
grant usage on schema auth, public to anon, authenticated, service_role;
grant execute on function auth.uid() to anon, authenticated, service_role;
