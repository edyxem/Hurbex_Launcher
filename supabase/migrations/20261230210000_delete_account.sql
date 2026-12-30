-- Deleting one's account (NF-VP-01, before v1.1). Tested by supabase/tests/run.ps1.
-- Everything a player has online hangs on their account ("on delete cascade"): profile, photo,
-- library shown, friendships, blocks, messages, invitations, planned games, link, groups they were
-- the last member of. One line removes it all, at once and for good.
-- No parameter on purpose: a player can only delete the account they are signed in with.
create function public.delete_account() returns void
language plpgsql security definer set search_path = '' as $$
begin
    if auth.uid() is null then raise exception 'signed_out'; end if;
    delete from auth.users where id = auth.uid();
end; $$;
revoke all on function public.delete_account() from public, anon;
grant execute on function public.delete_account() to authenticated;
