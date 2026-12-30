-- The functions Hurbex itself calls (20261230120000_friends_sync.sql): Hana and Ivo, then a group.
\o /dev/null
insert into auth.users (email) values ('newcomer@test.invalid');
insert into test.players select 'newcomer', id from auth.users where email = 'newcomer@test.invalid';
select test.expect('Signed in without a name: the server says so', test.did('newcomer', 'select sync_friends()'), '{"name": null}');
select test.expect('A name with an accent is refused', test.did('newcomer', $$select choose_name('Zoé')$$), 'name_bad');
select test.expect('A name already taken is refused', test.did('newcomer', $$select choose_name('chloe')$$), 'name_taken');
select test.expect('A good name', test.did('newcomer', $$select choose_name(' Hana ')$$), 'ok');
update test.players set name = 'hana' where name = 'newcomer';
select test.join_hurbex(p) from unnest(array['ivo', 'jade', 'kim']) p;
create function test.sync(player text, path text, after text default '0, 0') returns text language sql as $$
    select test.did(player, format('select sync_friends(null, %s) #>> %L', after, path));
$$;

select test.did('hana', $$select ask_friend('ivo')$$);
select test.expect('Ivo receives the request', test.sync('ivo', '{requests,0,name}'), 'hana');
select test.expect('Hana sees it waiting', test.sync('hana', '{sent,0,name}'), 'ivo');
select test.did('ivo', format('select accept_friend(%L)', test.id('hana')));
select test.expect('Accepted: Hana sees Ivo online', test.sync('hana', '{friends,0,online}'), 'true');

-- ---- Chat ----
create function test.writes(player text, recipient text, words text, key text) returns text language sql as $$
    select test.did(player, format('select send_message(%L, %L, %L)', test.id(recipient), words, key));
$$;
select test.writes('hana', 'ivo', 'Salut !', 'key-0001'), test.writes('hana', 'ivo', 'Salut !', 'key-0001');
select test.expect('The same message sent twice is kept once', test.did('ivo', $$select jsonb_array_length(sync_friends() -> 'messages')$$), '1');
select test.expect('...and counted unread once', test.sync('ivo', '{friends,0,unread}'), '1');
select test.did('ivo', format('select read_chat(%L, (select max(id) from messages), 0)', test.id('hana')));
select test.expect('Read', test.sync('ivo', '{friends,0,unread}'), '0');
select test.expect('Hana finds her own message with its key', test.sync('hana', '{messages,0,key}'), 'key-0001');
select test.expect('...Ivo does not see the key', test.sync('ivo', '{messages,0,key}'), null);
select test.expect('Nothing changed: a short answer', test.did('hana', $$select sync_friends(sync_friends() ->> 'mark')$$), '{"same": true}');
update messages set created_at = now() - interval '1 hour';
select test.writes('ivo', 'hana', 'Coucou', 'key-0002');
select test.expect('What is new, after the newest one she had (sent again on purpose)', test.did('hana', $$select string_agg(m ->> 'text', ', ') from jsonb_array_elements(sync_friends(null, (select min(id) from messages), 0) -> 'messages') m$$), 'Salut !, Coucou');
select test.expect_refused('Kim, a stranger, cannot write to Hana', test.writes('kim', 'hana', 'spam', 'key-0003'));
select test.expect('...and gets nothing of theirs', test.did('kim', $$select jsonb_array_length(sync_friends() -> 'messages')$$), '0');

-- ---- Playing, inviting, planning ----
select test.did('hana', $$select set_playing('Iron Vale', 1700000000000)$$);
select test.expect('Ivo sees her game', test.sync('ivo', '{friends,0,playing}'), 'Iron Vale');
select test.expect('...and since when', test.sync('ivo', '{friends,0,since}'), '1700000000000');
select test.did('hana', 'select set_sharing(false)');
select test.expect('She stops sharing: no game', test.sync('ivo', '{friends,0,playing}'), null);
select test.expect('...but still online', test.sync('ivo', '{friends,0,online}'), 'true');
select test.did('hana', format('select send_invite(%L, ''Iron Vale'')', test.id('ivo')));
select test.expect('An invitation counts as something to read', test.sync('ivo', '{friends,0,unread}'), '1');
select test.did('ivo', $$select answer_invite((select max(id) from invites), 'join')$$);
select test.expect('Hana gets the answer', test.sync('hana', '{invites,0,answer}'), 'join');
select test.did('hana', format('select plan_game(%L, ''Iron Vale'', %s)', test.id('ivo'), private.millis(now() + interval '1 day')));
select test.did('ivo', format('select plan_game(%L, ''Kassia'', %s)', test.id('hana'), private.millis(now() + interval '2 days')));
select test.expect('One planned game at a time: the last one', test.did('hana', $$select string_agg(p ->> 'game', ', ') from jsonb_array_elements(sync_friends() -> 'plans') p$$), 'Kassia');
update presence set updated_at = updated_at where user_id = test.id('ivo');
alter table presence disable trigger presence_touched;
update presence set updated_at = now() - interval '10 minutes' where user_id = test.id('ivo');
alter table presence enable trigger presence_touched;
select test.expect('Ivo closed Hurbex ten minutes ago: offline', test.sync('hana', '{friends,0,online}'), 'false');

-- ---- A group ----
select test.befriend('hana', 'jade');
select test.did('hana', format('select create_group(''Les trois'', array[%L, %L]::uuid[])', test.id('ivo'), test.id('jade')));
create function test.trio() returns uuid language sql stable as $$ select id from public.groups where name = 'Les trois'; $$;
select test.did('jade', format('select send_group_message(%L, ''On joue ?'', ''key-0004'')', test.trio()));
select test.expect('Ivo reads Jade, who is not his friend', test.sync('ivo', '{group_messages,0,from_name}') || ': ' || test.sync('ivo', '{group_messages,0,text}'), 'jade: On joue ?');
select test.expect('...unread', test.sync('ivo', '{groups,0,unread}'), '1');
select test.did('ivo', format('select read_group(%L, (select max(id) from group_messages))', test.trio()));
select test.expect('...then read', test.sync('ivo', '{groups,0,unread}'), '0');
select test.did('hana', format('select invite_group(%L, ''Iron Vale'')', test.trio()));
select test.did('ivo', $$select answer_group_invite((select max(id) from group_messages), 'join')$$);
select test.expect('Hana counts one yes', test.sync('hana', '{group_invites,0,accepted}'), '1');
select test.did('jade', format('select plan_group_game(%L, ''Iron Vale'', %s)', test.trio(), private.millis(now() + interval '1 day')));
select test.expect('The planned game of the group', test.sync('ivo', '{groups,0,plan,game}'), 'Iron Vale');
select test.did('jade', format('select leave_group(%L)', test.trio()));
select test.expect('Jade left: her message keeps her name', test.sync('ivo', '{group_messages,0,from_name}'), 'jade');
select test.expect_refused('Kim cannot write in the group', test.did('kim', format('select send_group_message(%L, ''hop'', ''key-0005'')', test.trio())));
select test.expect_refused('Without an account: nothing', test.did(null, 'select sync_friends()'));

select test.did('hana', format('select end_friendship(%L)', test.id('ivo')));
select test.expect('Friendship ended: Ivo has nobody', test.did('ivo', $$select jsonb_array_length(sync_friends() -> 'friends')$$), '0');
\o
