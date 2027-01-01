-- Taking back a message (20261230120000_friends_sync.sql), blocked players kept apart, old invitations.
-- Nessa and Osman are friends; Pavel knows both; Roxane and Osman: she blocked him.
\o /dev/null
select test.join_hurbex(p) from unnest(array['nessa', 'osman', 'pavel', 'roxane']) p;
select test.befriend('nessa', 'osman'); select test.befriend('nessa', 'pavel'); select test.befriend('nessa', 'roxane');
create function test.newest(player text) returns bigint language sql as $$ select max(id) from public.messages where sender = test.id(player); $$;
create function test.erases(player text, number bigint) returns text language sql as $$ select test.did(player, format('select delete_message(%s)', number)); $$;

select test.writes('nessa', 'osman', 'Oups', 'erase-0001');
select test.expect('Osman cannot erase what Nessa wrote', test.erases('osman', test.newest('nessa')), null);
select test.expect('...neither can a stranger to both', test.erases('kim', test.newest('nessa')), null);
select test.expect('...it is still there', test.sync('osman', '{messages,0,text}'), 'Oups');
select test.expect('...unread', test.sync('osman', '{friends,0,unread}'), '1');
create table test.number as select test.newest('nessa') as id;
select test.expect('Nessa erases it: the friend to warn is given', test.erases('nessa', (select id from test.number)), test.id('osman')::text);
select test.expect('...really erased', (select count(*)::text from public.messages where id = (select id from test.number)), '0');
select test.expect('...nothing left to read for Osman', test.sync('osman', '{friends,0,unread}'), '0');
select test.expect('...his Hurbex is told which one', test.sync('osman', '{erased,0}', (select id || ', 0' from test.number)), (select id::text from test.number));
select test.expect('...and hers (another PC)', test.sync('nessa', '{erased,0}'), (select id::text from test.number));
select test.expect('...nobody else', test.sync('pavel', '{erased}'), '[]');
select test.expect('Erased twice: nothing more happens', test.erases('nessa', (select id from test.number)), null);
select test.writes('osman', 'nessa', 'Quoi ?', 'erase-0002');
select test.expect('What comes after an erased message still comes', test.sync('nessa', '{messages,0,text}', (select id || ', 0' from test.number)), 'Quoi ?');
select test.expect_refused('The list of erased messages cannot be read directly', test.did('osman', 'select count(*) from private.erased'));
update private.erased set at = now() - interval '31 days';
select test.expect('After 30 days its number goes too', test.sync('osman', '{erased}'), '[]');
select test.erases('osman', test.newest('osman'));
select test.expect('...for good, at the next message erased', (select count(*)::text from private.erased), '1');

-- ---- In a group ----
select test.did('nessa', format('select create_group(''Effacer'', array[%L, %L]::uuid[])', test.id('osman'), test.id('pavel')));
create function test.eraser() returns uuid language sql stable as $$ select id from public.groups where name = 'Effacer'; $$;
select test.did('pavel', format('select send_group_message(%L, ''Trop vite'', ''erase-0003'')', test.eraser()));
delete from test.number; insert into test.number select max(id) from public.group_messages;
select test.expect('Nessa cannot erase what Pavel wrote in the group', test.did('nessa', format('select delete_group_message(%s)', (select id from test.number))), null);
select test.expect('Pavel can: the group to warn is given', test.did('pavel', format('select delete_group_message(%s)', (select id from test.number))), test.eraser()::text);
select test.expect('...every member is told', test.sync('osman', '{group_erased,0}'), (select id::text from test.number));
select test.expect('...and has nothing to read', test.did('osman', $$select g ->> 'unread' from jsonb_array_elements(sync_friends() -> 'groups') g where g ->> 'name' = 'Effacer'$$), '0');
select test.expect('...somebody outside is not', test.sync('roxane', '{group_erased}'), '[]');

-- ---- An account deleted with erased messages ----
select test.expect('Deleting an account that erased messages works', left(coalesce(test.did('pavel', 'select delete_account()'), ''), 7), '');
select test.expect('...and takes their numbers away', (select count(*)::text from private.erased where the_group is not null), '0');

-- ---- Blocked players are not put together ----
select test.join_hurbex('tilda'); select test.befriend('nessa', 'tilda');
select test.did('roxane', format('select block_player(%L)', test.id('osman')));
select test.expect('A group with Roxane and Osman, whom she blocked: refused, without saying why', test.did('nessa', format('select create_group(''Non'', array[%L, %L, %L]::uuid[])', test.id('roxane'), test.id('osman'), test.id('tilda'))), 'refused: not_together');
select test.expect('...nothing is left of it', (select count(*)::text from public.groups where name = 'Non'), '0');
select test.expect('...she cannot be added to his group either', test.did('nessa', format('select add_to_group(%L, %L)', test.eraser(), test.id('roxane'))), 'refused: not_together');
select test.expect('...somebody else can', test.did('nessa', format('select add_to_group(%L, %L)', test.eraser(), test.id('tilda'))), '');

-- ---- An old invitation ----
select test.did('nessa', format('select send_invite(%L, ''Iron Vale'')', test.id('tilda')));
select test.did('nessa', format('select invite_group(%L, ''Iron Vale'')', test.eraser()));
select test.expect('An invitation is something to read', test.sync('tilda', '{friends,0,unread}'), '1');
update public.invites set created_at = now() - interval '31 days' where recipient = test.id('tilda');
update public.group_messages set created_at = now() - interval '31 days' where game_name is not null and group_id = test.eraser();
select test.expect('...31 days old, it is neither shown', test.sync('tilda', '{invites}'), '[]');
select test.expect('...nor counted', test.sync('tilda', '{friends,0,unread}'), '0');
select test.expect('...in a group too', test.did('osman', $$select g ->> 'unread' from jsonb_array_elements(sync_friends() -> 'groups') g where g ->> 'name' = 'Effacer'$$), '0');
\o
