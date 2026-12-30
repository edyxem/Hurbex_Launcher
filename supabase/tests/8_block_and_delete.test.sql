-- Removing and blocking a player (20261229120000_blocks.sql), deleting an account
-- (20261230210000_delete_account.sql). Abel blocks Bree; Cleo is their friend to both; Dov a stranger.
\o /dev/null
select test.join_hurbex('abel'); select test.join_hurbex('bree'); select test.join_hurbex('cleo'); select test.join_hurbex('dov');
select test.befriend('abel', 'bree'); select test.befriend('abel', 'cleo'); select test.befriend('bree', 'cleo');
select test.did('cleo', format('select create_group(''Quatuor'', array[%L, %L]::uuid[])', test.id('abel'), test.id('bree')));
create function test.quartet() returns uuid language sql stable as $$ select id from public.groups where name = 'Quatuor'; $$;
create function test.told(player text, words text) returns text language sql as $$ -- in the group
    select test.did(player, format('select send_group_message(%L, %L, %L)', test.quartet(), words, md5(player || words)));
$$;
-- How many lines of the group this player receives from the other one.
create function test.hears(player text, other text) returns text language sql as $$
    select test.did(player, format('select count(*) from group_messages where group_id = %L and sender = %L', test.quartet(), test.id(other)));
$$;
select test.told('bree', 'before');

-- ---- Removing a friend ----
select test.did('abel', format('select plan_game(%L, ''Ember Rift'', 4102444800000)', test.id('cleo')));
select test.expect('A game is planned with Cleo', test.did('abel', 'select count(*) from plans'), '1');
select test.did('abel', format('select end_friendship(%L)', test.id('cleo')));
select test.expect('Friend removed: gone from Abel''s list', test.did('abel', 'select jsonb_array_length(sync_friends() -> ''friends'')'), '1');
select test.expect('...and Abel gone from hers', test.did('cleo', 'select jsonb_array_length(sync_friends() -> ''friends'')'), '1');
select test.expect('...nothing planned any more', (select count(*)::text from public.plans where owner = test.id('abel')), '0');
select test.expect('...she may ask again: she is not blocked', test.did('cleo', 'select ask_friend(''abel'')'), 'asked');
select test.did('abel', format('select accept_friend(%L)', test.id('cleo')));

-- ---- Blocking ----
select test.did('abel', format('select plan_game(%L, ''Ember Rift'', 4102444800000)', test.id('bree')));
select test.did('abel', format('select block_player(%L)', test.id('bree')));
select test.expect('Blocked: in the list of Abel, with her name', test.sync('abel', '{blocked,0,name}'), 'bree');
select test.expect('...no longer friends', test.did('abel', 'select jsonb_array_length(sync_friends() -> ''friends'')'), '1');
select test.expect('...nothing planned with her', (select count(*)::text from public.plans where friend = test.id('bree')), '0');
select test.expect('Bree cannot read that she is blocked', test.did('bree', 'select count(*) from blocks'), '0');
select test.expect('...her own list is empty', test.sync('bree', '{blocked}'), '[]');
select test.expect('...asking him: nobody has that name', test.did('bree', 'select ask_friend(''abel'')'), 'unknown');
select test.expect('...looking for him: the same', test.did('bree', 'select count(*) from find_player(''abel'')'), '0');
select test.expect('...a stranger still finds him', test.did('dov', 'select count(*) from find_player(''abel'')'), '1');
select test.did('abel', 'select my_invite_link()');
select test.expect('...his link says nothing to her', test.did('bree', format('select look_invite_link(%L) ->> ''state''', (select code from public.invite_links where owner = test.id('abel')))), 'unknown');
select test.expect('...and does not make them friends', test.did('bree', format('select accept_invite_link(%L)', (select code from public.invite_links where owner = test.id('abel')))), 'unknown');
select test.expect('...a stranger can still use it', test.did('dov', format('select look_invite_link(%L) ->> ''state''', (select code from public.invite_links where owner = test.id('abel')))), 'open');
select test.expect_refused('...she cannot write to him', test.did('bree', format('select send_message(%L, ''hey'', ''blocked-key-1'')', test.id('abel'))));
select test.expect_refused('...nor invite him', test.did('bree', format('select send_invite(%L, ''Ember Rift'')', test.id('abel'))));
select test.expect_refused('...nor plan a game', test.did('bree', format('select plan_game(%L, ''Ember Rift'', 4102444800000)', test.id('abel'))));
select test.expect_refused('...nor go around the functions', test.did('bree', format('insert into friendships (requester, addressee) values (%L, %L)', test.id('bree'), test.id('abel'))));
select test.expect('Abel asks her himself: he is told to unblock first', test.did('abel', 'select ask_friend(''bree'')'), 'blocked');

-- In the group they share.
select test.told('bree', 'after');
select test.told('abel', 'hello');
select test.expect('In their group, Abel no longer receives her lines', test.hears('abel', 'bree'), '0');
select test.expect('...nor their number to read', test.did('abel', format('select g ->> ''unread'' from jsonb_array_elements(sync_friends() -> ''groups'') g where g ->> ''id'' = %L', test.quartet())), '0');
select test.expect('...Cleo receives them all', test.hears('cleo', 'bree'), '2');
select test.expect('...and Bree sees nothing special', test.hears('bree', 'abel'), '1');

select test.expect('Nobody blocks in the name of another', left(test.did('dov', format('insert into blocks (blocker, blocked) values (%L, %L)', test.id('cleo'), test.id('abel'))), 7), 'refused');
select test.expect('...nor unblocks', test.did('bree', format('delete from blocks where blocker = %L', test.id('abel'))), '0 rows');
select test.expect_refused('Nobody blocks themself', test.did('abel', format('select block_player(%L)', test.id('abel'))));
select test.expect_refused('The rule itself cannot be asked', test.did('bree', format('select private.blocked_between(%L, %L)', test.id('abel'), test.id('bree'))));
select test.expect_refused('Without an account: nothing', test.did(null, format('select block_player(%L)', test.id('abel'))));
select test.did('dov', 'select ask_friend(''abel'')');
select test.did('abel', format('select block_player(%L)', test.id('dov')));
select test.expect('Blocking somebody who asks: the request goes', test.did('abel', 'select jsonb_array_length(sync_friends() -> ''requests'')'), '0');
select test.expect('...and cannot come back', test.did('dov', 'select ask_friend(''abel'')'), 'unknown');

select test.did('abel', format('select unblock_player(%L)', test.id('bree')));
select test.expect('Unblocked: her lines in the group are there again', test.hears('abel', 'bree'), '2');
select test.expect('...they are not friends for all that', test.did('abel', 'select jsonb_array_length(sync_friends() -> ''friends'')'), '1');
select test.expect('...she can ask', test.did('bree', 'select ask_friend(''abel'')'), 'asked');

-- ---- Deleting an account ----
select test.did('abel', format('select accept_friend(%L)', test.id('bree')));
select test.did('abel', format('select send_message(%L, ''bye'', ''delete-key-1'')', test.id('bree')));
select test.did('bree', format('select send_message(%L, ''bye you'', ''delete-key-2'')', test.id('abel')));
select test.did('abel', 'select set_shown(true, true)');
select test.did('abel', $$select set_library('Iron Vale')$$);
select test.expect_refused('Without an account, nothing to delete', test.did(null, 'select delete_account()'));
select test.expect_refused('Nobody deletes accounts around the function', test.did('bree', format('delete from auth.users where id = %L', test.id('abel'))));
select test.did('abel', 'select delete_account()');
select test.expect('Deleted: the account itself', (select count(*)::text from auth.users where id = test.id('abel')), '0');
-- Every table with a column that names a player, whatever its name: nothing may be forgotten the
-- day a new table is added.
create function test.traces(player uuid) returns text language plpgsql as $$
declare t record; n bigint; found_in text := '';
begin
    for t in select c.table_name, c.column_name from information_schema.columns c
             join information_schema.tables x using (table_schema, table_name)
             where c.table_schema = 'public' and x.table_type = 'BASE TABLE' and c.data_type = 'uuid' loop
        execute format('select count(*) from public.%I where %I = $1', t.table_name, t.column_name) into n using player;
        if n > 0 then found_in := found_in || t.table_name || '.' || t.column_name || ' '; end if;
    end loop;
    return found_in;
end; $$;
select test.expect('...and not one trace left in any table', test.traces(test.id('abel')), '');
select test.expect('...that check does see the traces of Bree', (test.traces(test.id('bree')) <> '')::text, 'true');
select test.expect('Bree and her account are still there', test.sync('bree', '{name}'), 'bree');
select test.expect('...without him among her friends', test.did('bree', 'select jsonb_array_length(sync_friends() -> ''friends'')'), '1');
select test.expect('...nor his lines in the group', (select count(*)::text from public.group_messages where group_id = test.quartet() and body = 'hello'), '0');
select test.expect('...the group goes on for the others', (select count(*)::text from public.group_members where group_id = test.quartet()), '2');
select test.expect('His other PC, still signed in for an hour: no name, nothing', test.sync('abel', '{name}'), null);
select test.expect_refused('...and it cannot take a name again', test.did('abel', 'select choose_name(''abel'')'));
select test.expect('His name is free for somebody else', test.did('dov', 'select choose_name(''abel'')'), 'ok');
\o
