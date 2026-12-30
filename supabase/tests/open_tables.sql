-- Older Supabase projects open every new table to the API roles (Row Level Security then decides
-- alone). Our rules must hold in both cases: run.ps1 -OpenTables.
alter default privileges in schema public grant all on tables to anon, authenticated, service_role;
alter default privileges in schema public grant all on functions to anon, authenticated, service_role;
alter default privileges in schema public grant all on sequences to anon, authenticated, service_role;
