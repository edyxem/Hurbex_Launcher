-- Every text a player can write has a limit: nobody keeps a gigabyte here. This list is read from the
-- database itself, so a column opened later without a limit makes this test fail.
\o /dev/null
create view test.open_columns as
    select c.oid as the_table, c.relname || '.' || a.attname as name, a.attnum
    from pg_class c join pg_namespace n on n.oid = c.relnamespace join pg_attribute a on a.attrelid = c.oid
    where n.nspname = 'public' and c.relkind = 'r' and a.attnum > 0 and not a.attisdropped
      and a.atttypid in ('text'::regtype, 'jsonb'::regtype, 'json'::regtype, 'bytea'::regtype, 'varchar'::regtype)
      and (has_column_privilege('authenticated', c.oid, a.attnum, 'insert') or has_column_privilege('authenticated', c.oid, a.attnum, 'update'));
select test.expect('Some columns are open (this test looks at something)', (select (count(*) > 5)::text from test.open_columns), 'true');
select test.expect('Each of them has a limit', (select string_agg(o.name, ', ' order by o.name) from test.open_columns o
    where not exists (select 1 from pg_constraint k where k.conrelid = o.the_table and k.contype = 'c' and o.attnum = any (k.conkey)
                      and pg_get_constraintdef(k.oid) ~ '(length\(.*<|\{\d+,\d+\}|= ANY)')), null);

select test.join_hurbex('big');
select test.expect_refused('1 MB in a wish list', test.did('big', format('insert into wishlist (user_id, game_name) values (%L, repeat(''x'', 1000000))', test.id('big'))));
select test.expect_refused('...in the profile: ' || c, test.did('big', format('update profiles set %I = to_jsonb(repeat(''x'', 1000000))%s', c, case when c = 'linked_accounts' then '' else '::text' end)))
    from unnest(array['avatar_url', 'accent_color', 'status', 'linked_accounts', 'bio']) c;
\o
